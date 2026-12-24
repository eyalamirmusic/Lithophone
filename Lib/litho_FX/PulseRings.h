#pragma once

#include <litho_Core/Maths.h>

#include <EACPModelsBlocks/EACPModelsBlocks.h>

namespace Litho::FX
{
struct Pulse
{
    Vec3 origin;

    // On the clock PulseRings::time runs on.
    float startTime = 0.f;

    float speed = 14.f;
    float maxRadius = 9.f;

    // Linear RGB, scaled by intensity.
    Vec3 colour {0.3f, 0.8f, 1.f};
    float intensity = 1.f;
};

struct PulseRingsProgram;

// Shells of light growing from where a stone was struck, seen where they pass
// through the scene's surfaces.
class PulseRings final : public EACPModels::Blocks::SceneEffect
{
public:
    static constexpr int maxPulses = 16;

    PulseRings();
    ~PulseRings() override;

    // Past maxPulses the oldest one gives way.
    void emit(const Pulse& pulse);
    void clear() { pulses.clear(); }

    // Those not yet faded out.
    int getNumLive() const;

    bool prepare(const eacp::GPU::RenderPipelineDescriptor& pipeline) override;
    void draw(eacp::GPU::RenderPass& pass,
              const EACPModels::Blocks::SceneEffectView& view) override;

    // Set every frame.
    float time = 0.f;

    // Of the leading edge at intensity 1.
    float radiance = 8.f;

private:
    void dropFaded();

    EACPModels::Vector<Pulse> pulses;
    EACPModels::Blocks::EffectNoise noise;
    EACPModels::Blocks::PipelinePrograms<PulseRingsProgram> program;
};
} // namespace Litho::FX
