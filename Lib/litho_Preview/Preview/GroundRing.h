#pragma once

#include <EACPModelsBlocks/EACPModelsBlocks.h>

struct GroundRingProgram;

// An additive ring of light on whatever the scene shows at the ground's height.
class GroundRing final : public EACPModels::Blocks::SceneEffect
{
public:
    GroundRing();
    ~GroundRing() override;

    bool prepare(const eacp::GPU::RenderPipelineDescriptor& pipeline) override;
    void draw(eacp::GPU::RenderPass& pass,
              const EACPModels::Blocks::SceneEffectView& view) override;

    // Set every frame, in beforeRender.
    EACPModels::Mat4 inverseViewProjection;

    EACPModels::Vec3 centre;
    float radius = 2.6f;
    float halfWidth = 0.12f;
    EACPModels::Vec3 radiance {0.3f, 2.4f, 3.f};

private:
    EACPModels::Blocks::EffectNoise noise;
    EACPModels::Blocks::PipelinePrograms<GroundRingProgram> program;
};
