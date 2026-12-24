#pragma once

#include <litho_Core/Maths.h>

#include <functional>
#include <optional>
#include <vector>

namespace Litho::Camera
{
// Upright, standing on its base centre.
struct Obstacle
{
    Vec3 base;
    float radius = 0.5f;
    float height = 2.f;
};

// Springs are critically damped; a rate is their frequency in 1/s, and they
// settle in about 5 / rate seconds. Pitch is positive looking up.
struct FollowSettings
{
    float armLength = 5.2f;
    float shortestArm = 0.9f;
    float pivotHeight = 0.75f;
    float shoulder = 0.35f;

    float defaultPitch = radians(-14.f);
    float lowestPitch = radians(-60.f);
    float highestPitch = radians(35.f);

    float lookRate = 28.f;
    float positionRate = 12.f;
    float verticalRate = 7.f;
    float airborneVerticalRate = 2.f;

    // Seconds of travel; the position spring gives back 2 / positionRate.
    float lookAheadSeconds = 0.25f;
    float lookAheadRate = 2.5f;

    float fovDegrees = 50.f;
    float fovSpeedGainDegrees = 4.f;
    float fovRate = 3.f;

    // Swinging behind the direction of travel once the player lets go.
    float driftDelay = 2.f;
    float driftFadeIn = 1.5f;
    float driftGain = 0.8f;
    float driftTopSpeed = 0.5f;

    float retractRate = 14.f;
    float extendRate = 2.5f;
    float obstacleFeather = 0.35f;
    float groundFeather = 0.3f;
};

struct FocusSettings
{
    float fadeRate = 3.f;
    float pointRate = 4.f;

    // How far off centre the focus may sit before the rig turns toward it.
    float widestBearing = radians(42.f);
    float widestElevation = radians(14.f);
    float turnGain = 3.f;
    float turnTopSpeed = 1.4f;

    float panShare = 0.4f;
    float widestPan = radians(14.f);
    float panRate = 3.5f;
    float extraArm = 0.6f;
};

struct TitleSettings
{
    float radius = 22.f;

    // The eye is level with the Heart's top, so that the pitch alone decides how
    // much sky is left over it for the title, all the way round.
    float height = 5.f;
    float pitch = radians(-3.f);
    float secondsPerTurn = 60.f;
    float startAzimuth = radians(205.f);
    float fovDegrees = 46.f;
};

// Close on Pip from his front quarter.
struct PortraitSettings
{
    // From the way he faces, toward his right.
    float bearing = radians(4.f);
    float distance = 3.8f;
    float height = 1.05f;
    float lookHeight = 0.55f;

    // To the side he looks toward.
    float leadRoom = radians(4.f);
    float pushIn = 0.12f;
    float swingSpeed = radians(2.5f);
    float fovDegrees = 38.f;
};

// High behind Pip and across the pool, with the whole ring of stones in view.
struct OverlookSettings
{
    float behindPip = 7.5f;
    float leastRadius = 21.f;
    float mostRadius = 24.8f;
    float height = 6.4f;

    float pitch = radians(-13.f);
    float lowestPitch = radians(-23.f);

    // How far under the middle Pip's feet may sink, clear of the interface.
    float lowestFeet = radians(14.f);
    float fovDegrees = 55.f;

    float leanShare = 0.35f;
    float widestLean = radians(12.f);
    float leanRate = 2.6f;
    float moveRate = 1.8f;

    float nudgeYaw = radians(35.f);
    float nudgePitch = radians(12.f);
};

struct FinaleSettings
{
    float radius = 22.5f;
    float height = 6.4f;

    // Used instead of height when Pip stands right in front of the eye.
    float heightNearPip = 3.4f;
    float driftRise = 0.9f;
    float driftRiseSeconds = 25.f;
    float driftSwing = radians(3.5f);
    float driftSwingSeconds = 70.f;

    // Off the line through the Heart and the sunrise, on Pip's side.
    float leastSwing = radians(13.f);
    float mostSwing = radians(28.f);

    // Of the top of the picture's subject, somewhat over the sun.
    float sunElevation = radians(16.f);
    float fovDegrees = 50.f;
    float nudgeYaw = radians(10.f);
    float nudgePitch = radians(6.f);
};

// The finale's beats, in seconds since the mode began. It ends as the finale's view.
struct ClimaxSettings
{
    // Close on Pip's face, with the Heart beside him.
    float reactionDistance = 3.6f;
    float reactionHeight = 1.05f;
    float reactionLookHeight = 0.85f;
    float reactionPushIn = 0.06f;
    float reactionDrift = radians(1.2f);
    float reactionFovDegrees = 40.f;
    float heartBesidePip = radians(30.f);
    float heartShare = 0.46f;

    // Over the ground, clear of the grass.
    float leastHeight = 0.9f;

    // Up and back until Pip stands before the Heart, low in the frame.
    float revealFrom = 4.6f;
    float revealSeconds = 3.8f;
    float revealDistance = 7.5f;
    float revealHeight = 3.8f;
    float revealLean = radians(48.f);
    float revealFeet = radians(15.f);
    float revealFovDegrees = 52.f;
    float widestRadius = 22.f;

    // Round the Heart, dipping toward it on the way.
    float sunriseFrom = 6.9f;
    float sunriseSeconds = 6.7f;
    float sunriseDip = 0.3f;
    float sunriseDistance = 31.f;
};

struct ShakeSettings
{
    float seconds = 0.4f;
    float frequency = 13.f;
    float yaw = radians(1.6f);
    float pitch = radians(1.8f);
    float travel = 0.04f;
};

struct Settings
{
    // The hollow from litho_Core, with nominal widths for the stones.
    static Settings forHollow();

    // The trunk of the chime tree in the hollow.
    static Obstacle treeTrunk();

    std::function<float(float x, float z)> groundHeight = [](float, float)
    { return 0.f; };

    std::vector<Obstacle> obstacles;

    // The dead tree. Its trunk is an obstacle too; this is how far its branches
    // reach, for the cinematic shots to keep it out of the foreground.
    std::optional<Obstacle> tree;
    Vec3 heart;
    float heartHeight = 5.2f;
    Vec3 east {1.f, 0.f, 0.f};

    // Least distance from the eye to the ground and to an obstacle's surface.
    float groundClearance = 0.35f;
    float obstacleClearance = 0.2f;

    // No mode change is quicker than this.
    float shortestBlend = 0.25f;

    FollowSettings follow;
    FocusSettings focus;
    TitleSettings title;
    PortraitSettings portrait;
    OverlookSettings overlook;
    FinaleSettings finale;
    ClimaxSettings climax;
    ShakeSettings shake;
};
} // namespace Litho::Camera
