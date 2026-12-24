#pragma once

#include <litho_Core/Maths.h>

#include <EACPModelsBlocks/EACPModelsBlocks.h>

namespace Litho::FX
{
struct HeartBeamProgram;

// A pillar of light rising from the Heart, and what it throws on the ground.
class HeartBeam final : public EACPModels::Blocks::SceneEffect
{
public:
    HeartBeam();
    ~HeartBeam() override;

    bool prepare(const eacp::GPU::RenderPipelineDescriptor& pipeline) override;
    void draw(eacp::GPU::RenderPass& pass,
              const EACPModels::Blocks::SceneEffectView& view) override;

    // Set every frame.
    float time = 0.f;

    // 0 is off; on the way to 1 it climbs, widens and brightens.
    float intensity = 0.f;

    // On the ground, at the beam's foot.
    Vec3 position;
    float height = 60.f;
    float radius = 1.1f;
    Vec3 colour {1.f, 0.72f, 0.36f};

    // Through its middle at full intensity.
    float radiance = 2.4f;

    // How much of what is behind its densest part it hides, 0 to 1.
    float cover = 0.75f;

private:
    EACPModels::Blocks::EffectNoise noise;
    EACPModels::Blocks::PipelinePrograms<HeartBeamProgram> program;
};
} // namespace Litho::FX
