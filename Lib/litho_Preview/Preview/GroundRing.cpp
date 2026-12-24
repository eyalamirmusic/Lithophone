#include "GroundRing.h"

#include <EACPModelsBlocks/Program/VectorPacking.h>

using namespace EACPModels;
using namespace EACPModels::Blocks;
using namespace eacp::GPU;

struct GroundRingProgram final : ComposedProgram
{
    GroundRingProgram() { compile(); }

    void reflectMembers(ShaderVisitor& visitor) override
    {
        effect.visit(visitor);
        EACP_GPU_FIELDS(visitor, inverseViewProjection, ring, light)
    }

    // The scene's depth is measured along the view axis, not along the ray.
    Float3 worldAt(const Float2& uv)
    {
        auto clip = float2(uv.x() * 2.f - 1.f, 1.f - uv.y() * 2.f);
        auto far = inverseViewProjection * float4(clip, 1.f, 1.f);
        auto ray = far.xyz() / far.w() - effect.eye.xyz();
        return effect.eye.xyz()
               + ray * (effect.sceneDepthAt(uv) / dot(ray, effect.forward.xyz()));
    }

    void define() override
    {
        auto corner = vertexInput(&FullscreenCornerVertex::position);
        setPosition(float4(corner, 0.f, 1.f));

        auto uv = effect.screenUv(fragmentCoordinate().xy());
        auto offset = worldAt(uv) - ring.xyz();
        auto away = abs(length(offset.xz()) - ring.w());
        auto glow = 1.f - smoothstep(light.w() * 0.4f, light.w(), away);
        auto onGround = 1.f - smoothstep(0.03f, 0.08f, abs(offset.y()));

        // An alpha of zero adds: the blend is One over OneMinusSourceAlpha.
        setFragment(float4(light.xyz() * (glow * onGround), 0.f));
    }

    EffectUniforms effect;
    Uniform<Float4x4> inverseViewProjection;

    // xyz: the centre; w: the radius.
    Uniform<Float4> ring;
    // xyz: the radiance; w: half the ring's width.
    Uniform<Float4> light;
};

GroundRing::GroundRing() = default;
GroundRing::~GroundRing() = default;

bool GroundRing::prepare(const RenderPipelineDescriptor& pipeline)
{
    if (noise.get() == nullptr)
        return false;

    return program.prepare(effectPipeline(pipeline),
                           [](GroundRingProgram& made)
                           { made.setVertices(fullscreenCorners); });
}

void GroundRing::draw(RenderPass& pass, const SceneEffectView& view)
{
    program->effect.set(view, pass.targetWidth(), pass.targetHeight());
    program->effect.noise = *noise.get();
    program->inverseViewProjection = inverseViewProjection;
    program->ring = withW(centre, radius);
    program->light = withW(radiance, halfWidth);
    pass.draw(*program);
}
