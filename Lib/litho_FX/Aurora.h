#pragma once

#include <litho_Core/Maths.h>

#include <EACPModelsBlocks/EACPModelsBlocks.h>

namespace Litho::FX
{
struct AuroraProgram;

// Curtains of light over the north-eastern sky, behind everything.
class Aurora final : public EACPModels::Blocks::SceneEffect
{
public:
    Aurora();
    ~Aurora() override;

    bool prepare(const eacp::GPU::RenderPipelineDescriptor& pipeline) override;
    void draw(eacp::GPU::RenderPass& pass,
              const EACPModels::Blocks::SceneEffectView& view) override;

    // Set every frame.
    float time = 0.f;

    // 0 is off, 1 the full night's.
    float strength = 1.f;

    // From 0, calm, to 1, flaring as the stones ring.
    float energy = 0.f;

    float radiance = 0.16f;

private:
    EACPModels::Blocks::EffectNoise noise;
    EACPModels::Blocks::PipelinePrograms<AuroraProgram> program;
};
} // namespace Litho::FX
