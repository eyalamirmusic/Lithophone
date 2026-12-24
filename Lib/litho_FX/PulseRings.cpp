#include "PulseRings.h"

#include "ScreenProgram.h"

#include <EACPModelsBlocks/Program/VectorPacking.h>

namespace Litho::FX
{
using namespace eacp::GPU;
using EACPModels::Blocks::withW;

namespace
{
// How long the ground keeps glowing once the front has gone by.
constexpr auto afterglowSeconds = 1.1f;

struct PulseInstance
{
    Vec4 bounds;
    // w: how far the front has come.
    Vec4 origin;
    // w: the radius it fades out at.
    Vec4 light;
    // x: the speed, y: what sets its noise apart, z: the seconds since it began,
    // w: the brightest it gets.
    Vec4 motion;
};

// Of the radiance: past it light would bleach to white on the screen.
constexpr auto ceilingShare = 0.17f;

// How much of what is behind the brightest light gives way to it, so that it
// keeps its colour in daylight.
constexpr auto cover = 0.5f;

// Young, it is a small bright shell round its origin: it comes up as it grows.
float shareBorn(const Pulse& pulse, float front)
{
    return smoothstep(0.f, std::min(3.f, pulse.maxRadius * 0.45f), front);
}

float lifetimeOf(const Pulse& pulse)
{
    return pulse.maxRadius / pulse.speed + afterglowSeconds;
}
} // namespace

struct PulseRingsProgram final : ScreenProgram
{
    PulseRingsProgram() { compile(); }

    void define() override
    {
        auto ray = placeOnScreen(instanceInput(&PulseInstance::bounds, 1));
        auto origin = varying(instanceInput(&PulseInstance::origin, 1));
        auto light = varying(instanceInput(&PulseInstance::light, 1));
        auto motion = varying(instanceInput(&PulseInstance::motion, 1));

        // Two by two pixels, so that silhouettes stay smooth. The one nearest
        // the pulse is what the noise and the shading are taken at.
        const Float3 offsets[] = {worldNear(ray, -0.5f, -0.5f) - origin.xyz(),
                                  worldNear(ray, 0.5f, -0.5f) - origin.xyz(),
                                  worldNear(ray, -0.5f, 0.5f) - origin.xyz(),
                                  worldNear(ray, 0.5f, 0.5f) - origin.xyz()};

        auto nearer = [](const Float3& a, const Float3& b)
        { return select(dot(a, a) < dot(b, b), a, b); };

        auto offset =
            nearer(nearer(offsets[0], offsets[1]), nearer(offsets[2], offsets[3]));
        auto away = length(offset);
        auto glow = var(float3(constant(0.f), 0.f, 0.f));

        auto shine = [&]
        {
            auto seconds = motion.z();
            auto seeded = offset + motion.y();

            // The front runs ahead and lags in places, so it is no compass circle.
            auto broad = noiseAt(seeded * 1.1f);
            auto fine = noiseAt(seeded * 3.7f + 11.f);
            auto warp = (broad - 0.5f) * 0.42f + (fine - 0.5f) * 0.12f;
            auto grown = smoothstep(0.f, 1.5f, away);

            auto softness = 0.02f + 0.0022f * effect.sceneDepthAt(pixelUv());

            auto bandsAt = [&](const Float3& tap)
            {
                auto behind = origin.w() + warp * grown - length(tap);
                auto risen = smoothstep(-softness, softness, behind);
                auto past = max(behind, 0.f);

                auto rippleAt = [&](float lag, float width)
                {
                    auto share = (behind - lag) / width;
                    return exp(-share * share);
                };

                auto edge = risen
                            * (exp(-past / (0.045f + softness * 0.7f))
                               + 0.09f * exp(past * -3.5f));
                auto ripples = rippleAt(0.75f, 0.045f) * 0.24f
                               + rippleAt(1.3f, 0.055f) * 0.13f
                               + rippleAt(1.95f, 0.07f) * 0.07f;
                auto trail = risen * exp(past * -0.75f);
                return float3(edge, ripples * risen, trail);
            };

            auto bands = (bandsAt(offsets[0]) + bandsAt(offsets[1])
                          + bandsAt(offsets[2]) + bandsAt(offsets[3]))
                         * 0.25f;

            // Threads of energy: where two drifting noises agree.
            auto outward = offset / max(away, 0.05f) * (seconds * 2.2f);
            auto curled = seeded + float3(fine, broad, 1.f - fine) * 0.55f;
            auto first = noiseAt((curled - outward) * 2.9f);
            auto second = noiseAt((curled - outward * 0.6f).zxy() * 6.3f + 5.f);
            auto crossing = abs(first - 0.5f + (second - 0.5f) * 0.45f);
            auto swell = smoothstep(0.35f, 0.75f, second);
            auto thread = exp(-crossing / (0.013f + softness * 0.45f)) * (0.35f + 0.9f * swell)
                          + 0.22f * exp(crossing * -9.f);

            auto normal = normalAt(ray);
            auto toOrigin = -offset / max(away, 0.05f);
            auto facing = 0.4f + 0.6f * clamp(dot(normal, toOrigin) + 0.75f, 0.f, 1.f);
            auto detail = surfaceDetail();

            auto reach = clamp(away / light.w(), 0.f, 1.f);
            auto remaining = 1.f - reach * reach;
            auto spread = remaining * smoothstep(0.f, 0.3f, remaining)
                          / (0.7f + 0.05f * away);
            auto cooling =
                exp(max(seconds - away / motion.x(), 0.f) * -3.2f)
                * (1.f
                   - smoothstep(0.55f * afterglowSeconds,
                                afterglowSeconds,
                                seconds - light.w() / motion.x()));

            auto edge = bands.x() * (0.55f + 0.9f * thread + 0.5f * broad);
            auto wake = bands.y() * (0.35f + 0.4f * swell + thread)
                        + bands.z() * (0.016f + 0.095f * thread);

            // Bright light bleaches on its way to the screen: what is dimmer
            // than the edge keeps a deeper colour.
            auto brightest = max(max(light.x(), light.y()), max(light.z(), 1e-4f));
            auto deep = light.xyz() * light.xyz() / brightest;
            auto white = float3(constant(1.f), 1.f, 1.f) * (brightest * 0.015f);
            auto lit = mix(deep, light.xyz(), 0.35f) * edge
                       + mix(deep, light.xyz(), 0.1f) * wake + white * edge * edge;

            glow = lit * (spread * cooling * facing * detail);
        };

        // Only what the light is near, and so never the sky.
        auto isNear = (away < min(light.w(), origin.w() + 0.6f));
        ifThen(isNear, shine);

        auto strongest = max(max(glow.get().x(), glow.get().y()), glow.get().z());
        auto fullness = strongest / (strongest + motion.w());
        setFragment(float4(glow.get() * (1.f - fullness), fullness * cover));
    }
};

PulseRings::PulseRings() = default;
PulseRings::~PulseRings() = default;

void PulseRings::emit(const Pulse& pulse)
{
    dropFaded();

    if (pulses.size() == maxPulses)
        pulses.erase(pulses.begin());

    pulses.add(pulse);
}

int PulseRings::getNumLive() const
{
    auto count = 0;

    for (const auto& pulse: pulses)
        if (time < pulse.startTime + lifetimeOf(pulse))
            ++count;

    return count;
}

void PulseRings::dropFaded()
{
    auto hasFaded = [this](const Pulse& pulse)
    { return time >= pulse.startTime + lifetimeOf(pulse); };
    pulses.eraseIf(hasFaded);
}

bool PulseRings::prepare(const RenderPipelineDescriptor& pipeline)
{
    return prepareProgram(program, noise, pipeline) && getNumLive() > 0;
}

void PulseRings::draw(RenderPass& pass, const EACPModels::Blocks::SceneEffectView& view)
{
    dropFaded();
    auto instances = EACPModels::Vector<PulseInstance> {};

    for (const auto& pulse: pulses)
    {
        auto seconds = time - pulse.startTime;

        if (seconds < 0.f)
            continue;

        auto front = seconds * pulse.speed;
        auto reach = std::min(front + 0.6f, pulse.maxRadius);
        auto extent = Vec3 {reach, reach, reach};
        auto bounds = screenBoundsOf(view.lighting.viewProjection,
                                     pulse.origin - extent,
                                     pulse.origin + extent);

        if (isEmpty(bounds))
            continue;

        auto seed = std::fmod(pulse.startTime * 7.31f + pulse.origin.x, 50.f) + 60.f;
        instances.add({bounds,
                       withW(pulse.origin, front),
                       withW(pulse.colour
                                 * (pulse.intensity * radiance
                                    * shareBorn(pulse, front)),
                             pulse.maxRadius),
                       {pulse.speed, seed, seconds, radiance * ceilingShare}});
    }

    if (instances.empty())
        return;

    program->setView(view, pass, *noise.get());
    program->setInstances(1, instances.data(), instances.size());
    pass.drawInstanced(*program, instances.size());
}
} // namespace Litho::FX
