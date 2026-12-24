#pragma once

#include "CameraDirector.h"
#include "EffectsDirector.h"
#include "GameState.h"
#include "HudDirector.h"
#include "LookDirector.h"

#include <litho_Core/Layout.h>
#include <litho_Render/GameRenderer.h>

#include <array>
#include <optional>

namespace Litho
{
class Level;

// Everything seen: poses, glows, lights, water, sky and camera.
class Presentation
{
public:
    Presentation(Level& levelToShow, Render::Quality quality);

    Render::GameRenderer& gameRenderer() { return renderer; }

    // What the Director calls as things happen.
    void struck(const Strike& strike);
    void sung(int stone);
    void heartCalled();
    void hushed();
    void roundCompleted(int round);
    void finaleBegan();

    // Behind Pip again, with nothing left moving.
    void reset(const Snapshot& now);

    // Once a simulation step, after the Director's.
    void step(const Snapshot& now, const Vec2& look, float dt);

    // amount is how far the frame lies from the step before the last to the last.
    void render(eacp::GPU::Frame& frame, float amount, float seconds);

    void showHud(bool shouldShow) { hud.setVisible(shouldShow); }

    // Once; without it there are no light effects or particles.
    void addEffects() { effects.addTo(renderer.options()); }

    // Debug: prints how the look changes.
    void logLook() { lookDirector.startLogging(); }

    // Debug: see CameraDirector.
    void holdPortrait(float bearing) { camera.holdPortrait(bearing); }

    float cameraYaw() const { return camera.yaw(); }
    Vec3 cameraEye() const { return camera.pose().eye; }
    Vec3 cameraForward() const { return camera.forward(); }

private:
    struct Glow
    {
        float level() const { return std::max(flash, held); }

        // A strike's, dying away, and a sung note's while it lasts.
        float flash = 0.f;
        float held = 0.f;
    };

    struct Ripple
    {
        Vec2 start;
        Vec2 end;
        float radius = 0.f;
        float strength = 0.f;
        float age = 0.f;
    };

    using Glows = std::array<Glow, Layout::stoneCount + 1>;

    // Per step.
    void fadeGlows(const Progress& progress, float dt);
    void disturbWater(float dt);
    void ripplePool(const Vec3& position, float radius, float strength);

    // Per frame.
    void poseWorld(float amount);
    void lightWorld(float amount);
    void flushRipples();
    EACPModels::SceneCamera sceneCamera(float amount) const;

    // The integration points of litho_Particles, litho_FX and litho_HUD.
    void prepareEffects(eacp::GPU::Frame& frame, float amount, float seconds);
    void drawOverlay(eacp::GPU::Frame& frame, float amount, float seconds);

    float glowLevel(int index) const;
    std::optional<Vec3> antennaTip() const;

    Render::Scene& scene;

    // Before the renderer, whose options point into it.
    EffectsDirector effects;
    Render::GameRenderer renderer;
    LookDirector lookDirector {renderer};

    std::array<Render::NodeHandle, (std::size_t) Anim::jointCount> pipJoints;
    eacp::Vector<Render::NodeHandle> rockNodes;
    eacp::Vector<Render::NodeHandle> chimeNodes;
    std::array<Render::MaterialHandle, Layout::stoneCount + 1> glyphs;
    Render::MaterialHandle crown;
    Render::MaterialHandle lantern;
    Render::MaterialHandle eyes;
    Render::MaterialHandle antennaBulb;
    Render::MaterialHandle mushrooms;

    Snapshot previous;
    Snapshot current;
    Camera::Pose previousView;
    CameraDirector camera;
    Glows glows;
    std::vector<Ripple> ripples;
    HudDirector hud;
    float clock = 0.f;
};
} // namespace Litho
