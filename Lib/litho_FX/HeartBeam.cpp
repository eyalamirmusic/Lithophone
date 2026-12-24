#include "HeartBeam.h"

#include "ScreenProgram.h"

#include <EACPModelsBlocks/Program/VectorPacking.h>

namespace Litho::FX
{
using namespace eacp::GPU;
using EACPModels::Blocks::withW;

namespace
{
// In radii: where the pillar's haze ends, and the light on the ground.
constexpr auto hazeReach = 3.f;
constexpr auto poolReach = 12.f;
} // namespace

struct HeartBeamProgram final : ScreenProgram
{
    HeartBeamProgram() { compile(); }

    void reflectMembers(ShaderVisitor& visitor) override
    {
        ScreenProgram::reflectMembers(visitor);
        EACP_GPU_FIELDS(visitor, bounds, foot, light, shape)
    }

    void define() override
    {
        auto ray = placeOnScreen(bounds);
        auto pillar = pillarAlong(ray);
        auto pool = poolOn(ray);

        // It hides some of what is behind it, or a bright sky would wash it out.
        auto strongest = max(max(pillar.x(), pillar.y()), pillar.z());
        auto density = strongest / max(light.w(), 1e-4f);
        auto covered = shape.w() * (1.f - exp(density * -2.2f));
        setFragment(float4(pillar + pool, covered));
    }

    // Through a soft cylinder standing on its foot. Distances are in depth
    // along the view axis.
    Float3 pillarAlong(const Float3& ray)
    {
        auto fromFoot = effect.eye.xyz() - foot.xyz();
        auto reach = foot.w() * hazeReach;

        auto a = max(dot(ray.xz(), ray.xz()), 1e-5f);
        auto halfB = dot(fromFoot.xz(), ray.xz());
        auto c = dot(fromFoot.xz(), fromFoot.xz()) - reach * reach;
        auto inside = halfB * halfB - a * c;
        auto root = sqrt(max(inside, 0.f));

        auto entry = max((-halfB - root) / a, 0.05f);
        auto climb = select(abs(ray.y()) < 1e-4f, 1e-4f, ray.y());
        auto atFoot = -fromFoot.y() / climb;
        auto atTop = (shape.x() - fromFoot.y()) / climb;
        auto start = max(entry, min(atFoot, atTop));
        auto end = min((-halfB + root) / a, max(atFoot, atTop));

        // Four neighbours, so that silhouettes in front of it stay smooth.
        auto depths = float4(depthNear(-0.5f, -0.5f),
                             depthNear(0.5f, -0.5f),
                             depthNear(-0.5f, 0.5f),
                             depthNear(0.5f, 0.5f));

        auto stride = (end - start) / steps;
        auto gathered = var(float3(constant(0.f), 0.f, 0.f));
        auto taken = var(constant(0.f));

        auto march = [&]
        {
            auto depth = start + (taken.get() + 0.5f) * stride;
            auto seen = dot(clamp((depths - depth) / stride + 0.5f, 0.f, 1.f),
                            float4(constant(0.25f), 0.25f, 0.25f, 0.25f));
            auto place = fromFoot + ray * depth;
            gathered = gathered.get() + emissionAt(place) * seen;
            taken = taken.get() + 1.f;
        };

        auto marchAll = [&] { loop(taken.get() < steps, march); };
        ifThen((inside > 0.f) && (stride > 0.f), marchAll);

        return gathered.get() * (max(stride, 0.f) * length(ray) / foot.w());
    }

    // From the foot, in metres.
    Float3 emissionAt(const Float3& place)
    {
        auto high = place.y();
        auto away = length(place.xz()) / foot.w();
        auto squared = away * away;

        // Strands wind round the axis and climb.
        auto turn = high * 0.16f - shape.y() * 0.5f;
        auto cosine = cos(turn);
        auto sine = sin(turn);
        auto wound = float2(place.x() * cosine - place.z() * sine,
                            place.x() * sine + place.z() * cosine)
                     / foot.w();
        auto rising = high - shape.y() * 5.5f;
        auto broad = noiseAt(float3(wound.x() * 1.3f, rising * 0.22f, wound.y() * 1.3f));
        auto fine =
            noiseAt(float3(wound.x() * 3.1f + 7.f, rising * 0.55f, wound.y() * 3.1f));
        auto strands = broad * 0.62f + fine * 0.38f;
        auto contrast = 0.10f + 2.1f * smoothstep(0.44f, 0.74f, strands);

        auto core = exp(squared * -22.f) * (0.6f + broad);
        auto body = exp(squared * -2.6f) * contrast;
        auto haze = exp(squared * -0.55f) - 0.0071f;

        auto share = high / shape.x();
        auto front = shape.z() * 1.35f;
        auto climbed = 1.f - smoothstep(front - 0.35f, front, share);
        auto fade = climbed * smoothstep(0.f, 1.2f, high) * exp(share * -1.7f)
                    * (1.f - smoothstep(0.6f, 1.f, share));

        auto white = float3(constant(1.f), 0.96f, 0.88f);
        auto deep = light.xyz() * light.xyz() / max(light.w(), 1e-4f);
        auto lit = deep * (body * 0.62f + max(haze, 0.f) * 0.06f)
                   + (light.xyz() * 0.4f + white * light.w() * 0.6f) * (core * 0.8f);
        return lit * fade;
    }

    // What the pillar throws on the surfaces round its foot.
    Float3 poolOn(const Float3& ray)
    {
        auto depth = effect.sceneDepthAt(pixelUv());
        auto offset = effect.eye.xyz() + ray * depth - foot.xyz();
        auto away = length(offset.xz()) / foot.w();
        auto result = var(float3(constant(0.f), 0.f, 0.f));

        auto shine = [&]
        {
            // As from a tall lamp, whose nearest light is level with the point
            // and whose brightest stands a little over the ground.
            auto toLamp = normalize(
                float3(-offset.x(), foot.w() * (1.f + away * 0.7f), -offset.z()));
            auto turned = clamp(dot(normalAt(ray), toLamp) * 0.85f + 0.15f, 0.f, 1.f);
            // What stands inside the pillar is lit from all round.
            auto facing = mix(0.8f, turned, smoothstep(0.55f, 1.1f, away));
            auto edge = clamp(1.f - away / poolReach, 0.f, 1.f);
            auto falloff = edge * edge / (1.f + away * away * 0.35f);

            // Light running outward, as through water.
            auto plan = offset.xz();
            auto drift = shape.y() * 0.9f;
            auto first = noiseAt(float3(plan.x() * 1.5f, drift, plan.y() * 1.5f));
            auto second = noiseAt(
                float3(plan.x() * 3.1f + 3.f, drift * 1.4f + 9.f, plan.y() * 3.1f));
            auto vein = exp((abs(first - 0.5f) + abs(second - 0.5f)) * -9.f);
            auto level = 1.f - smoothstep(foot.w(), foot.w() * 9.f, abs(offset.y()));

            result = light.xyz()
                     * (falloff * facing * surfaceDetail() * level
                        * (0.20f + 0.50f * vein));
        };

        ifThen(away < poolReach, shine);
        return result.get();
    }

    static constexpr auto steps = 28.f;

    Uniform<Float4> bounds;
    // w: the radius.
    Uniform<Float4> foot;
    // w: the brightest channel.
    Uniform<Float4> light;
    // x: the height, y: the time, z: the intensity, w: the cover.
    Uniform<Float4> shape;
};

HeartBeam::HeartBeam() = default;
HeartBeam::~HeartBeam() = default;

bool HeartBeam::prepare(const RenderPipelineDescriptor& pipeline)
{
    return prepareProgram(program, noise, pipeline) && intensity > 0.f;
}

void HeartBeam::draw(RenderPass& pass, const EACPModels::Blocks::SceneEffectView& view)
{
    auto amount = saturate(intensity);
    auto width = radius * lerp(0.45f, 1.f, amount);
    auto reach = width * poolReach;
    auto bounds = screenBoundsOf(view.lighting.viewProjection,
                                 position - Vec3 {reach, width * 9.f, reach},
                                 position + Vec3 {reach, height, reach});

    if (isEmpty(bounds))
        return;

    auto light = colour * (radiance * amount);
    program->setView(view, pass, *noise.get());
    program->bounds = bounds;
    program->foot = withW(position, width);
    program->light = withW(light, std::max({light.x, light.y, light.z}));
    program->shape = Vec4 {height, std::fmod(time, 1000.f), amount, cover};
    pass.draw(*program);
}
} // namespace Litho::FX
