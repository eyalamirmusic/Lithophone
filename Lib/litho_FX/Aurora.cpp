#include "Aurora.h"

#include "ScreenProgram.h"

namespace Litho::FX
{
using namespace eacp::GPU;

namespace
{
// The ribbons are laid out facing north and turned 35 degrees to the east, where
// both the title's camera and the calls' see open sky.
constexpr auto turnedCosine = 0.819f;
constexpr auto turnedSine = 0.574f;

struct Ribbon
{
    // How far north it hangs, in units of its lower edge's height.
    float north;
    float sway;
    float phase;
    float brightness;
};

constexpr Ribbon ribbons[] = {
    {2.3f, 0.55f, 0.f, 0.9f}, {3.7f, 0.7f, 2.1f, 1.f}, {5.3f, 0.9f, 4.4f, 0.6f}};
} // namespace

struct AuroraProgram final : ScreenProgram
{
    AuroraProgram() { compile(); }

    void reflectMembers(ShaderVisitor& visitor) override
    {
        ScreenProgram::reflectMembers(visitor);
        EACP_GPU_FIELDS(visitor, look)
    }

    void define() override
    {
        auto ray = placeOnScreen(float4(constant(-1.f), -1.f, 1.f, 1.f));
        auto way = normalize(ray);
        auto light = var(float3(constant(0.f), 0.f, 0.f));

        auto isSkyAt = [&](float x, float y)
        { return step(skyDepth, depthNear(x, y)); };
        auto open = (isSkyAt(-0.5f, -0.5f) + isSkyAt(0.5f, -0.5f)
                     + isSkyAt(-0.5f, 0.5f) + isSkyAt(0.5f, 0.5f))
                    * 0.25f;

        auto rise = max(way.y(), 0.02f);
        auto level = way.xz() / rise;
        auto plan = float2(level.x() * turnedCosine + level.y() * turnedSine,
                           level.y() * turnedCosine - level.x() * turnedSine);
        auto stride = 1.f / steps;
        auto share = var(constant(0.5f / steps));

        auto march = [&]
        {
            addCurtainsAt(light, plan, share.get(), stride);
            share = share.get() + stride;
        };

        auto marchAll = [&] { loop(share.get() < 1.f, march); };
        ifThen((open > 0.f) && (way.y() > 0.02f), marchAll);

        // A low ray crosses a curtain in fewer steps.
        auto crossing = min(length(plan), 9.f);
        auto horizon = smoothstep(0.03f, 0.14f, way.y());
        setFragment(float4(
            light.get() * (open * horizon * look.y() * stride * crossing), 0.f));
    }

    // Where a ray, plan * height from the eye, passes a level of the curtains;
    // share is how far up them it is.
    void addCurtainsAt(Var<Float3>& light,
                       const Float2& plan,
                       const Float& share,
                       float stride)
    {
        auto seconds = look.x();
        auto energy = look.z();
        auto level = 1.f + share * depthOfCurtain;
        auto place = plan * level;

        // How far one step moves across a curtain, which it is blurred by.
        auto moved = plan * (depthOfCurtain * stride * 1.1f);

        for (const auto& ribbon: ribbons)
        {
            auto x = place.x();
            auto drift = seconds * 0.035f;
            auto phase = ribbon.phase;

            // Pushing it sideways as it goes north is what makes it fold over.
            auto fold = place.y() * 2.1f + drift * 2.3f + phase;
            auto crease = place.y() * 6.3f - drift * 3.1f + phase;
            auto bent = x + 0.34f * sin(fold) + 0.10f * sin(crease);
            auto bending = 0.71f * cos(fold) + 0.63f * cos(crease);
            auto low = bent * 0.83f + drift + phase;
            auto middle = bent * 2.1f - drift * 1.7f + phase * 1.7f;
            auto high = bent * 5.3f + drift * 3.7f + phase * 2.9f;
            auto path = ribbon.sway
                        * (sin(low) + 0.42f * sin(middle) + 0.12f * sin(high));
            auto slope = ribbon.sway
                         * (0.83f * cos(low) + 0.88f * cos(middle) + 0.64f * cos(high));

            auto away = place.y() + ribbon.north + path;
            auto across = moved.y() + slope * (moved.x() + moved.y() * bending);
            auto lean = 1.f + slope * slope;
            auto width = 0.0016f * lean + across * across;
            auto glowWidth = width + 0.05f * lean;

            auto shine = [&]
            {
                auto sheet =
                    exp(-away * away / width) * sqrt(0.0016f * lean / width)
                    + 0.10f * exp(-away * away / glowWidth);

                // Taken where the ray meets the curtain rather than at the
                // step, or each step would show as a row of its own.
                auto alongStep = moved.x() + moved.y() * bending;
                auto along =
                    bent - away * alongStep * across / (across * across + 1e-4f);

                // Rays stand up the curtain: they change along it, not up it.
                auto fine = effect.noiseAt(
                    float2(along * 0.55f + phase, drift * 0.35f + phase));
                auto finer = effect.noiseAt(
                    float2(along * 1.9f - phase, drift * 0.8f + phase * 0.5f));
                auto rays =
                    clamp((fine.x() * 0.6f + finer.x() * 0.4f - 0.30f) * 2.4f,
                          0.f,
                          1.4f);
                auto patch = sin(along * 0.7f - drift * 2.f + phase * 1.3f);
                auto patches = 0.35f + 0.65f * smoothstep(-0.5f, 0.9f, patch);

                // A flare runs along the curtain.
                auto running =
                    0.5f + 0.5f * sin(along * 1.6f - seconds * 2.4f + phase);
                auto flare = energy * (0.7f + 1.9f * running * running * running);

                auto tall = (0.16f + 0.42f * rays) * (1.f + 0.6f * flare);
                auto profile =
                    smoothstep(0.f, 0.07f, share) * exp(-share / max(tall, 0.05f))
                    * (1.f - smoothstep(0.75f, 1.f, share));

                light = light.get()
                        + colourAt(share / (1.f + 0.4f * flare), flare)
                              * (sheet * profile * patches * (0.25f + rays)
                                 * (1.f + flare) * ribbon.brightness);
            };

            ifThen(away * away < glowWidth * 6.f, shine);
        }
    }

    Float3 colourAt(const Float& share, const Float& flare)
    {
        auto hem = float3(constant(0.55f), 0.32f, 0.62f);
        auto green = float3(constant(0.10f), 1.f, 0.46f);
        auto teal = float3(constant(0.06f), 0.62f, 0.72f);
        auto violet = float3(constant(0.48f), 0.16f, 0.95f);

        auto low = mix(hem, green, smoothstep(0.f, 0.10f, share));
        auto middle = mix(low, teal, smoothstep(0.12f, 0.36f, share));
        auto high = mix(middle, violet, smoothstep(0.26f, 0.66f, share));
        return high * (1.f + 0.2f * flare);
    }

    static constexpr auto steps = 38.f;
    // From the lower edge to the top, in units of the lower edge's height.
    static constexpr auto depthOfCurtain = 1.1f;

    // x: the time, y: the radiance, z: the energy.
    Uniform<Float4> look;
};

Aurora::Aurora() = default;
Aurora::~Aurora() = default;

bool Aurora::prepare(const RenderPipelineDescriptor& pipeline)
{
    return prepareProgram(program, noise, pipeline) && strength > 0.f;
}

void Aurora::draw(RenderPass& pass, const EACPModels::Blocks::SceneEffectView& view)
{
    // Scaled so that a curtain seen face on is about as bright as radiance.
    constexpr auto gain = 9.f;
    program->setView(view, pass, *noise.get());
    program->look =
        Vec4 {time, radiance * gain * saturate(strength), saturate(energy), 0.f};
    pass.draw(*program);
}
} // namespace Litho::FX
