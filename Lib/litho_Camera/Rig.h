#pragma once

#include "Cinematics.h"
#include "Clearance.h"
#include "Climax.h"
#include "FollowCamera.h"
#include "Settings.h"
#include "Shake.h"
#include "Transition.h"
#include "View.h"

#include <optional>

namespace Litho::Camera
{
enum class Mode
{
    Title,

    // One move of the blend's length that ends as Follow, behind Pip; the
    // player's look counts once it has landed.
    Intro,
    Follow,
    Finale,

    // Close on Pip from the front; Intro or Follow then swings round behind him.
    Portrait,

    // The whole ring from high behind Pip, leaning a little toward the focus.
    Overlook,

    // The end of the game: Pip's face, the Heart over him, then Finale's view, in
    // the time that the settings tell.
    Climax
};

class Rig
{
public:
    explicit Rig(Settings settingsToUse, Mode startMode = Mode::Title);

    // Takes effect in the next update. Smooth however short the blend.
    void setMode(Mode newMode, float blendSeconds);
    Mode mode() const { return currentMode; }
    bool blending() const { return transition.active(); }

    // Cuts a blend that is on its way short, to be there in so many seconds.
    void hurry(float seconds);

    // While following, keeps the point and Pip both in view.
    void setFocus(const std::optional<Vec3>& point, float weight = 1.f);

    // 0.3 is a tap, 1 the most there is; they add up.
    void addShake(float amount);

    void update(const Target& target, const LookInput& look, float dt);

    const Pose& pose() const { return currentPose; }

    // The heading on screen, without the shake. Forward is
    // (sin yaw, 0, cos yaw) and right is (-cos yaw, 0, sin yaw).
    float yaw() const { return placed.yaw; }

private:
    struct Request
    {
        Mode mode = Mode::Title;
        float seconds = 0.f;
    };

    void start(const Target& target);
    void step(const Target& target, const LookInput& look, float dt);
    void resetMode(Mode newMode, const Target& target);
    void updateMode(const Target& target, const LookInput& look, float dt);
    View modeView() const;
    View placeClear(float dt);
    void changeMode(const Request& change,
                    const Target& before,
                    const Target& target,
                    const LookInput& look,
                    float dt);
    bool shouldGoTheLongWay(const Vec3& centre,
                            const Vec3& from,
                            const Vec3& to) const;
    bool crossesTheHeart(const Vec3& from, const Vec3& to) const;

    Settings settings;
    Mode currentMode;
    std::optional<Request> requested;
    std::optional<float> hurried;
    bool started = false;

    TitleOrbit title;
    FollowCamera follow;
    FinaleCrane finale;
    Portrait portrait;
    Overlook overlook;
    Climax climax;
    Focus focus;

    Transition transition;
    Spring<float> lift;
    Clearance clearance;
    Shake shake;

    // Before clearance and shake; one step apart.
    View ideal;
    View idealBefore;
    float lastStep = 1.f / 120.f;

    // After clearance, before shake.
    View placed;

    Target lastTarget;
    Pose currentPose;
};
} // namespace Litho::Camera
