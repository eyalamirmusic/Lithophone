#pragma once

#include "EffectsDirectorLandmarks.h"
#include "GameState.h"

#include <litho_FX/Effects.h>
#include <litho_Particles/System.h>

#include <array>
#include <optional>
#include <vector>

namespace Litho
{
// What the effects take from the look of the moment.
struct EffectsLook
{
    // 0 is off, 1 the full night's.
    float aurora = 0.f;
    float fireflies = 0.f;

    // The sun's radiance on the dust in the air.
    Vec3 moteLight;
    Vec3 towardSun {1.f, 0.f, 0.f};
};

EffectsLook effectsLookAt(const LookState& state);

// What a frame's effects follow.
struct EffectsFrame
{
    // As in Presentation::render.
    float amount = 1.f;
    float seconds = 0.f;

    EffectsLook look;
    float exposure = 1.f;

    // The stones' and the Heart's glow, 0 to about 1.
    std::array<float, Layout::stoneCount + 1> glows {};

    Vec3 pip;
    Vec3 lantern;
    float lanternFlicker = 1.f;
    std::optional<Vec3> antennaBulb;
};

// Turns what happens in the game into light: rings, halos, the Heart's beam, the
// aurora and particles. It must outlive the options it is added to.
class EffectsDirector
{
public:
    explicit EffectsDirector(const Landmarks& landmarksToUse);

    // Once; without it nothing is simulated or drawn.
    void addTo(EACPModels::Render::RenderOptions& options);

    // As things happen, before the step they happen in.
    void struck(const Strike& strike);
    void sung(int stone);
    void heartCalled();
    void roundCompleted();
    void finaleBegan();

    // Nothing left in the air.
    void reset();

    // Once a simulation step.
    void step(const Snapshot& now, float dt);

    // With no pass open, before the renderer's call.
    void render(eacp::GPU::Frame& frame, const EffectsFrame& shown);

private:
    struct Call
    {
        float strength = 0.f;
        float age = 0.f;
    };

    struct WaitingBurst
    {
        Particles::Burst burst;
        float age = 0.f;
    };

    // The lights' own, before the exposure's say.
    struct Radiances
    {
        float aurora = 0.f;
        float beam = 0.f;
        float pulses = 0.f;
        float halos = 0.f;
    };

    void followPhase(const Progress& progress, float dt);
    void throwSparks(const Impact& impact);
    // Of rubble landing in the grass while the stone by it rings.
    void shakeOffLight(const Impact& impact);
    // By a wrong note.
    void hushed();
    void burst(const Particles::Burst& wanted);

    void showLights(const EffectsFrame& shown);
    void showHalos(const EffectsFrame& shown);
    void moveParticles(eacp::GPU::Frame& frame, const EffectsFrame& shown);
    void callFireflies();

    Landmarks landmarks;
    FX::Effects lights;
    Radiances tuned;
    Particles::System particles;

    std::array<Call, Layout::stoneCount> calls;
    std::vector<WaitingBurst> bursts;
    float clock = 0.f;
    float sparkPause = 0.f;
    float auroraEnergy = 0.f;
    float beam = 0.f;
    float rise = 0.f;

    // Since the finale began, while it or free play lasts.
    std::optional<float> finaleAge;
    bool wasWrong = false;
    bool isAdded = false;
};
} // namespace Litho
