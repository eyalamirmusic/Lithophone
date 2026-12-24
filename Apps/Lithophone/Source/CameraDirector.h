#pragma once

#include "GameState.h"

#include <litho_Camera/Rig.h>

#include <optional>

namespace Litho
{
// Points the camera rig at whatever the game is about.
class CameraDirector
{
public:
    explicit CameraDirector(const std::vector<Camera::Obstacle>& obstacles);

    // Cuts to the phase's view; an intro starts out on the title's orbit.
    void reset(const Snapshot& now);

    // Once a simulation step. look is as in Controls.
    void step(const Snapshot& now, const Vec2& look, float dt);

    const Camera::Pose& pose() const { return shown; }
    Vec3 forward() const { return normalize(shown.lookAt - shown.eye); }

    // Without any shake. Forward is (sin yaw, 0, cos yaw), as for Player.
    float yaw() const { return rig.yaw(); }

    // Debug: shows Pip close up instead, from this far round from his front toward
    // his right. The game goes on as if it did not.
    void holdPortrait(float bearing) { portraitBearing = bearing; }

private:
    Camera::Pose portraitOf(const PipState& pip) const;
    Camera::Mode shotFor(const Snapshot& now) const;
    void giveBack(const Snapshot& now, const Vec2& look, float dt);
    void cutTo(Camera::Mode next);
    void aim(const Progress& progress);
    void shake(const PlayerEvents& events);
    Camera::Pose rumbling(const Camera::Pose& pose) const;

    Camera::Settings settings;
    Camera::Rig rig;
    Camera::Pose shown;
    Camera::Mode shot = Camera::Mode::Title;

    // Since the finale's last beat: whether the player has reached for the controls,
    // and how far he turned the view of late.
    bool isTakenBack = false;
    float recentLook = 0.f;

    // Seconds since the ground began to rumble, or -1.
    float rumbleTime = -1.f;

    std::optional<float> portraitBearing;
};
} // namespace Litho
