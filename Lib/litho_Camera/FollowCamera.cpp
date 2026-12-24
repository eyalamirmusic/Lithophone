#include "FollowCamera.h"
#include "Clearance.h"

#include <litho_Core/Layout.h>

#include <algorithm>

namespace Litho::Camera
{
namespace
{
Vec3 flat(const Vec3& v)
{
    return {v.x, 0.f, v.z};
}

float beyond(float value, float limit)
{
    return value - std::clamp(value, -limit, limit);
}

// The most the rig may face away from a focus this far from Pip and still see it
// within the bearing: the arm sets the eye back, so a near focus allows more.
float widestTurnFrom(float distanceToFocus, float armLength, float bearing)
{
    auto reach = armLength * std::sin(bearing);
    auto atFocus = std::asin(std::min(1.f, reach / distanceToFocus));
    auto always = 1.f - smoothstep(0.75f, 1.f, distanceToFocus / reach);
    return lerp(bearing + atFocus, pi, always);
}
} // namespace

void FollowCamera::reset(const Settings& settings,
                         const Target& target,
                         float newYaw)
{
    const auto& s = settings.follow;

    yawGoal = newYaw;
    pitchGoal = s.defaultPitch;
    yaw.snap(yawGoal);
    pitch.snap(pitchGoal);
    sinceSteered = 0.f;

    anchor.snap(flat(target.position));
    anchorHeight.snap(target.position.y);
    lookAhead.snap({});
    verticalRate.snap(s.verticalRate);
    arm.snap(s.armLength);
    fov.snap(s.fovDegrees);
    focusAmount.snap(0.f);
    pan.snap(0.f);

    auto open = openArm(settings,
                        pivot(settings),
                        lookVector(yaw.value, pitch.value) * -1.f,
                        s.armLength);
    arm.snap(open);
}

void FollowCamera::update(const Settings& settings,
                          const Target& target,
                          const LookInput& look,
                          const Focus& focus,
                          float dt)
{
    steer(settings, look, dt);
    move(settings, target, dt);
    turnTowardFocus(settings, focus, dt);
    driftBehind(settings, target, dt);

    const auto& s = settings.follow;
    pitchGoal = std::clamp(pitchGoal, s.lowestPitch, s.highestPitch);
    yaw.update(yawGoal, s.lookRate, dt);
    pitch.update(pitchGoal, s.lookRate, dt);

    fitArm(settings, dt);
}

void FollowCamera::steer(const Settings& settings, const LookInput& look, float dt)
{
    const auto& s = settings.follow;

    yawGoal += look.yawDelta;
    pitchGoal =
        std::clamp(pitchGoal + look.pitchDelta, s.lowestPitch, s.highestPitch);

    auto turning = std::abs(look.yawDelta) + std::abs(look.pitchDelta);
    sinceSteered = turning > 0.02f * dt ? 0.f : sinceSteered + dt;
}

void FollowCamera::move(const Settings& settings, const Target& target, float dt)
{
    const auto& s = settings.follow;

    anchor.update(flat(target.position), s.positionRate, dt);

    verticalRate.update(
        target.grounded ? s.verticalRate : s.airborneVerticalRate, 20.f, dt);
    anchorHeight.update(target.position.y, verticalRate.value, dt);

    auto travel = flat(target.velocity);
    lookAhead.update(travel * s.lookAheadSeconds, s.lookAheadRate, dt);

    auto fast = smoothstep(Pip::walkSpeed, Pip::runSpeed, length(travel));
    fov.update(s.fovDegrees + s.fovSpeedGainDegrees * fast, s.fovRate, dt);
}

// Only ever turns as far as it takes, and gives way while the player steers.
void FollowCamera::turnTowardFocus(const Settings& settings,
                                   const Focus& focus,
                                   float dt)
{
    const auto& s = settings.focus;
    auto wanted = focus.point ? saturate(focus.weight) : 0.f;

    if (focus.point && focusAmount.value < 0.02f)
        focusPoint.snap(*focus.point);

    focusPoint.update(focus.point.value_or(focusPoint.goal), s.pointRate, dt);
    focusAmount.update(wanted, s.fadeRate, dt);

    auto amount = saturate(focusAmount.value);
    auto centre = anchor.value
                  + Vec3 {0.f, anchorHeight.value + settings.follow.pivotHeight, 0.f};
    auto across = flat(focusPoint.value - centre);
    auto away = std::max(length(across), 0.3f);
    auto armLength = settings.follow.armLength + s.extraArm;

    auto turn = angleDifference(yawGoal, headingOf(across));
    // The arm as it is: the stone itself may be what keeps it short.
    auto excess = beyond(turn, widestTurnFrom(away, arm.value, s.widestBearing));

    auto eye = centre - lookVector(yawGoal, pitchGoal) * armLength;
    auto fromEye = focusPoint.value - eye;
    auto rise = beyond(elevationOf(fromEye) - pitchGoal, s.widestElevation);

    auto hand = amount * smoothstep(0.3f, 0.9f, sinceSteered);
    auto speed = [&](float error)
    {
        return std::clamp(error * s.turnGain, -s.turnTopSpeed, s.turnTopSpeed)
               * hand;
    };

    yawGoal += speed(excess) * dt;
    pitchGoal += speed(rise) * dt;

    auto bearing = angleDifference(yaw.value, headingOf(fromEye));
    auto panGoal = std::clamp(bearing * s.panShare, -s.widestPan, s.widestPan);
    pan.update(panGoal * amount, s.panRate, dt);
}

void FollowCamera::driftBehind(const Settings& settings,
                               const Target& target,
                               float dt)
{
    const auto& s = settings.follow;

    auto travel = flat(target.velocity);
    auto strength =
        smoothstep(s.driftDelay, s.driftDelay + s.driftFadeIn, sinceSteered)
        * smoothstep(0.8f, 2.f, length(travel)) * (1.f - saturate(focusAmount.value));

    if (strength <= 0.f)
        return;

    auto turn = angleDifference(yawGoal, headingOf(travel));

    // Running at the camera is a choice; do not swing round for it.
    auto away = 1.f - smoothstep(radians(140.f), radians(172.f), std::abs(turn));
    auto speed = std::clamp(turn * s.driftGain, -s.driftTopSpeed, s.driftTopSpeed);

    yawGoal += speed * strength * away * dt;
    pitchGoal += (s.defaultPitch - pitchGoal) * 0.35f * strength * dt;
}

void FollowCamera::fitArm(const Settings& settings, float dt)
{
    const auto& s = settings.follow;

    auto full =
        s.armLength + settings.focus.extraArm * saturate(focusAmount.value);
    auto open = openArm(settings,
                        pivot(settings),
                        lookVector(yaw.value, pitch.value) * -1.f,
                        full);

    arm.update(open, open < arm.value ? s.retractRate : s.extendRate, dt);
}

Vec3 FollowCamera::pivot(const Settings& settings) const
{
    const auto& s = settings.follow;
    auto shoulder = s.shoulder * lerp(0.5f, 1.f, saturate(arm.value / s.armLength));

    return anchor.value + lookAhead.value
           + Vec3 {0.f, anchorHeight.value + s.pivotHeight, 0.f}
           + rightVector(yaw.value) * shoulder;
}

View FollowCamera::view(const Settings& settings) const
{
    return {.eye =
                pivot(settings) - lookVector(yaw.value, pitch.value) * arm.value,
            .yaw = yaw.value + pan.value,
            .pitch = pitch.value,
            .distance = arm.value + 4.f,
            .fovDegrees = fov.value};
}
} // namespace Litho::Camera
