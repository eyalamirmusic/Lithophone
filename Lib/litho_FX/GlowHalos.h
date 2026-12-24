#pragma once

#include <litho_Core/Maths.h>

#include <EACPModelsBlocks/EACPModelsBlocks.h>

#include <span>

namespace Litho::FX
{
struct Halo
{
    Vec3 position;
    Vec3 colour {1.f, 1.f, 1.f};
    float intensity = 1.f;

    // Where the faint skirt ends, in metres.
    float radius = 0.8f;

    // How far in front of the point the lamp's own surface may lie without
    // hiding it.
    float clearance = 0.2f;
};

struct GlowHalosProgram;

// The glare round small bright things, dimmed as the scene covers them.
class GlowHalos final : public EACPModels::Blocks::SceneEffect
{
public:
    static constexpr int maxHalos = 32;

    GlowHalos();
    ~GlowHalos() override;

    // Replaces the last frame's; those past maxHalos are left out.
    void set(std::span<const Halo> halosToShow);

    bool prepare(const eacp::GPU::RenderPipelineDescriptor& pipeline) override;
    void draw(eacp::GPU::RenderPass& pass,
              const EACPModels::Blocks::SceneEffectView& view) override;

    // Of the core at intensity 1.
    float radiance = 5.f;

    // How much of a bright halo's light is smeared across, from 0 to 1.
    float streak = 0.35f;

private:
    EACPModels::Vector<Halo> halos;
    EACPModels::Blocks::EffectNoise noise;
    EACPModels::Blocks::PipelinePrograms<GlowHalosProgram> program;
};
} // namespace Litho::FX
