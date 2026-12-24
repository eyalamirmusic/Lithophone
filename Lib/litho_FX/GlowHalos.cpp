#include "GlowHalos.h"

#include "ScreenProgram.h"

#include <EACPModelsBlocks/Program/VectorPacking.h>

#include <algorithm>

namespace Litho::FX
{
using namespace eacp::GPU;
using EACPModels::Blocks::withW;

namespace
{
// The quad is this much wider than high, for the streak.
constexpr auto stretch = 2.4f;

struct HaloInstance
{
    // w: the radius.
    Vec4 place;
    // w: the streak's share.
    Vec4 light;
    // x: the clearance.
    Vec4 shape;
};
} // namespace

struct GlowHalosProgram final : ScreenProgram
{
    GlowHalosProgram() { compile(); }

    void define() override
    {
        auto corner = vertexInput(&Corner::position) * 2.f - 1.f;
        auto place = instanceInput(&HaloInstance::place, 1);
        auto light = instanceInput(&HaloInstance::light, 1);
        auto shape = instanceInput(&HaloInstance::shape, 1);

        auto right = normalize(toRight.xyz());
        auto up = normalize(toTop.xyz());
        auto centre = effect.viewProjection * float4(place.xyz(), 1.f);
        auto quad = float2(corner.x() * stretch, corner.y());
        auto world = place.xyz() + (right * quad.x() + up * quad.y()) * place.w();
        setPosition(effect.viewProjection * float4(world, 1.f));

        // How much of a disc round the point is seen: it fades over the time
        // an edge takes to cross the disc.
        auto depth = effect.viewDepthOf(place.xyz());
        auto middle = centre.xy() / max(centre.w(), 1e-3f);
        auto spread = 0.07f * place.w() / max(centre.w(), 1e-3f);
        auto discSize =
            float2(spread / length(toRight.xyz()), spread / length(toTop.xyz()));
        auto open = constant(0.f);

        for (auto index = 0; index < discPoints; ++index)
        {
            auto angle = (float) index * 2.39996f;
            auto radius = std::sqrt(((float) index + 0.5f) / discPoints);
            auto tap =
                middle
                + float2(discSize.x() * (radius * std::cos(angle)),
                         discSize.y() * (radius * std::sin(angle)));
            auto uv = float2(tap.x() * 0.5f + 0.5f, 0.5f - tap.y() * 0.5f);
            auto gap = effect.sceneDepthAt(uv) - depth + shape.x();
            open = open + smoothstep(-0.12f, 0.f, gap);
        }

        auto shown = varying(open * (1.f / discPoints));
        auto at = varying(quad);
        auto colour = varying(light);
        auto reach = varying(float2(depth, place.w()));

        auto squared = dot(at, at);
        auto rim = clamp(1.f - squared, 0.f, 1.f);
        auto core = exp(squared * -420.f) + 0.16f * exp(squared * -60.f);
        auto skirt = 0.0032f / (0.024f + squared) * rim * rim;

        auto across = abs(at.x()) * (1.f / stretch);
        auto end = clamp(1.f - across, 0.f, 1.f);
        auto line = exp(abs(at.y()) * -46.f) * exp(across * -4.5f) * end * end;

        // What stands nearer than the light covers its glow.
        auto behind = effect.sceneDepthAt(pixelUv()) - reach.x();
        auto uncovered = smoothstep(-1.3f, -0.25f, behind / reach.y());

        auto glow =
            colour.xyz() * ((core + skirt) * uncovered + line * colour.w() * uncovered);
        auto white = float3(constant(1.f), 1.f, 1.f) * (exp(squared * -900.f) * uncovered)
                     * dot(colour.xyz(), float3(constant(0.2f), 0.2f, 0.2f));
        setFragment(float4((glow + white) * shown, 0.f));
    }

    static constexpr auto discPoints = 20;
};

GlowHalos::GlowHalos() = default;
GlowHalos::~GlowHalos() = default;

void GlowHalos::set(std::span<const Halo> halosToShow)
{
    halos.clear();

    for (const auto& halo: halosToShow)
        if (halo.intensity > 0.f && halo.radius > 0.f && halos.size() < maxHalos)
            halos.add(halo);
}

bool GlowHalos::prepare(const RenderPipelineDescriptor& pipeline)
{
    return prepareProgram(program, noise, pipeline) && !halos.empty();
}

void GlowHalos::draw(RenderPass& pass, const EACPModels::Blocks::SceneEffectView& view)
{
    auto instances = EACPModels::Vector<HaloInstance> {};

    for (const auto& halo: halos)
    {
        const auto& camera = view.lighting.camera;
        auto depth = dot(halo.position - camera.eye, normalize(camera.forward));

        if (depth < 0.15f)
            continue;

        // Close to the eye it fades out rather than filling the picture.
        auto nearFade = smoothstep(0.15f, 0.8f, depth);
        auto isBright = smoothstep(0.6f, 1.6f, halo.intensity);
        instances.add(
            {withW(halo.position, halo.radius),
             withW(halo.colour * (halo.intensity * radiance * nearFade),
                   streak * isBright),
             {halo.clearance, 0.f, 0.f, 0.f}});
    }

    if (instances.empty())
        return;

    program->setView(view, pass, *noise.get());
    program->setInstances(1, instances.data(), instances.size());
    pass.drawInstanced(*program, instances.size());
}
} // namespace Litho::FX
