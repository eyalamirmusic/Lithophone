#include "Cinematics.h"

#include <algorithm>

namespace Litho::Camera
{
namespace
{
// The least angle about the Heart between an eye outside the tree and the tree.
constexpr auto clearOfTree = radians(17.f);

float treeAzimuth(const Settings& settings)
{
    return azimuthOf(settings.tree->base - settings.heart);
}

// Steers the orbit inside the tree, which would else sweep across the lens.
float orbitRadius(const Settings& settings, float azimuth)
{
    if (!settings.tree)
        return settings.title.radius;

    auto toTree = settings.tree->base - settings.heart;
    auto beforeTree = std::hypot(toTree.x, toTree.z) - settings.tree->radius - 1.3f;
    auto inside = std::min(beforeTree, settings.title.radius);
    auto apart = std::abs(angleDifference(azimuth, treeAzimuth(settings)));
    auto near = 1.f - smoothstep(radians(12.f), radians(38.f), apart);
    return lerp(settings.title.radius, inside, near);
}

float awayFromTree(const Settings& settings, float azimuth)
{
    if (!settings.tree)
        return azimuth;

    auto apart = angleDifference(treeAzimuth(settings), azimuth);

    if (std::abs(apart) >= clearOfTree)
        return azimuth;

    return azimuth + std::copysign(clearOfTree, apart) - apart;
}
} // namespace

float insideTree(const Settings& settings, float azimuth, float radius)
{
    if (!settings.tree)
        return radius;

    auto toTree = settings.tree->base - settings.heart;
    auto inside = std::hypot(toTree.x, toTree.z) - settings.tree->radius - 1.f;
    auto apart = std::abs(angleDifference(azimuth, treeAzimuth(settings)));
    auto near = 1.f - smoothstep(radians(9.f), radians(22.f), apart);

    // The lesser of the two, with the corner rounded.
    auto overlap = std::max(3.f - std::abs(radius - inside), 0.f);
    auto lesser = std::min(radius, inside) - overlap * overlap / 12.f;
    return lerp(radius, lesser, near);
}

void TitleOrbit::reset(float newAzimuth)
{
    azimuth = newAzimuth;
}

void TitleOrbit::update(const Settings& settings, float dt)
{
    azimuth += twoPi / settings.title.secondsPerTurn * dt;
}

View TitleOrbit::view(const Settings& settings) const
{
    const auto& s = settings.title;

    // A slow rise and fall, so the orbit never looks mechanical.
    auto height = s.height + 0.2f * std::sin(azimuth * 2.f);
    auto radius = orbitRadius(settings, azimuth);

    return {.eye = settings.heart + fromAzimuth(azimuth, radius, height),
            // Unwrapped, unlike headingOf.
            .yaw = -halfPi - azimuth,
            .pitch = s.pitch,
            .distance = radius,
            .fovDegrees = s.fovDegrees};
}

void Portrait::reset(const Target& target)
{
    pip = target;
    time = 0.f;
}

void Portrait::update(const Target& target, float dt)
{
    pip = target;
    time += dt;
}

View Portrait::view(const Settings& settings) const
{
    const auto& s = settings.portrait;

    auto bearing = s.bearing + s.swingSpeed * time;
    auto away = std::max(s.distance - s.pushIn * time, 0.75f * s.distance);
    auto eye = pip.position + headingVector(pip.facingYaw - bearing) * away
               + Vec3 {0.f, s.height, 0.f};
    auto look = pip.position + Vec3 {0.f, s.lookHeight, 0.f} - eye;

    return {.eye = eye,
            // Unwrapped, unlike headingOf(look).
            .yaw = pip.facingYaw - bearing + pi - s.leadRoom,
            .pitch = elevationOf(look),
            .distance = length(look),
            .fovDegrees = s.fovDegrees};
}

void Overlook::reset(const Settings& settings,
                     const Target& target,
                     float currentYaw)
{
    pip = target.position;

    // Where to look from if Pip is right at the Heart, and near enough else.
    azimuth.snap(-halfPi - currentYaw);
    auto place = placeFor(settings);
    azimuth.snap(place.azimuth);
    radius.snap(place.radius);
    pitch.snap(pitchFor(settings));
    lean.snap(0.f);
    nudgeYawGoal = 0.f;
    nudgePitchGoal = 0.f;
    nudgeYaw.snap(0.f);
    nudgePitch.snap(0.f);
}

void Overlook::update(const Settings& settings,
                      const Target& target,
                      const LookInput& look,
                      const Focus& focus,
                      float dt)
{
    const auto& s = settings.overlook;

    pip = target.position;
    auto place = placeFor(settings);
    azimuth.update(place.azimuth, s.moveRate, dt);
    radius.update(place.radius, s.moveRate, dt);
    pitch.update(pitchFor(settings), s.moveRate, dt);

    auto leanGoal = 0.f;

    if (focus.point)
    {
        auto toHeart = -halfPi - azimuth.value;
        auto bearing =
            angleDifference(toHeart, headingOf(*focus.point - eye(settings)));
        leanGoal = std::clamp(bearing * s.leanShare, -s.widestLean, s.widestLean)
                   * saturate(focus.weight);
    }

    lean.update(leanGoal, s.leanRate, dt);

    auto nudged = [&](float goal, float delta, float limit)
    { return std::clamp(goal + delta, -limit, limit) * std::exp(-0.3f * dt); };

    nudgeYawGoal = nudged(nudgeYawGoal, look.yawDelta, s.nudgeYaw);
    nudgePitchGoal = nudged(nudgePitchGoal, look.pitchDelta, s.nudgePitch);
    nudgeYaw.update(nudgeYawGoal, 12.f, dt);
    nudgePitch.update(nudgePitchGoal, 12.f, dt);
}

Overlook::Place Overlook::placeFor(const Settings& settings) const
{
    const auto& s = settings.overlook;

    auto out = pip - settings.heart;
    out.y = 0.f;
    auto away = length(out);

    // Close to the Heart a step would swing the eye far, so it counts for less.
    auto held = fromAzimuth(azimuth.value, 1.f) * std::max(5.f - away, 0.f);
    auto wanted = awayFromTree(settings, azimuthOf(out + held));

    return {.azimuth = azimuth.value + angleDifference(azimuth.value, wanted),
            .radius =
                std::clamp(away + s.behindPip, s.leastRadius, s.mostRadius)};
}

Vec3 Overlook::eye(const Settings& settings) const
{
    return settings.heart
           + fromAzimuth(azimuth.value, radius.value, settings.overlook.height);
}

float Overlook::pitchFor(const Settings& settings) const
{
    const auto& s = settings.overlook;
    auto feet = elevationOf(pip - eye(settings));
    return std::clamp(feet + s.lowestFeet, s.lowestPitch, s.pitch);
}

View Overlook::view(const Settings& settings) const
{
    return {.eye = eye(settings),
            .yaw = -halfPi - azimuth.value + lean.value + nudgeYaw.value,
            .pitch = pitch.value + nudgePitch.value,
            .distance = radius.value,
            .fovDegrees = settings.overlook.fovDegrees};
}

void FinaleCrane::reset(const Settings& settings,
                        const Target& target,
                        std::optional<float> sideToUse)
{
    time = 0.f;
    pip.snap(target.position);

    auto fromHeart = target.position - settings.heart;
    auto south = dot(fromHeart, cross(settings.east, {0.f, 1.f, 0.f}));
    side = sideToUse ? *sideToUse : clearSide(settings, south < 0.f ? -1.f : 1.f);

    auto framing = frame(settings);
    yaw.snap(framing.yaw);
    pitch.snap(framing.pitch);
    nudgeYawGoal = 0.f;
    nudgePitchGoal = 0.f;
    nudgeYaw.snap(0.f);
    nudgePitch.snap(0.f);
}

// Pip's side, unless the tree would stand in the foreground there.
float FinaleCrane::clearSide(const Settings& settings, float pipSide) const
{
    if (!settings.tree)
        return pipSide;

    auto south = cross(settings.east, {0.f, 1.f, 0.f});
    auto toTree = settings.tree->base - settings.heart;
    auto isBehind = dot(toTree, settings.east) < 0.f;
    auto treeSide = dot(toTree, south) < 0.f ? -1.f : 1.f;
    return isBehind ? -treeSide : pipSide;
}

bool FinaleCrane::isOnTheTreesSide(const Settings& settings) const
{
    if (!settings.tree)
        return false;

    auto toTree = settings.tree->base - settings.heart;
    auto south = cross(settings.east, {0.f, 1.f, 0.f});
    return dot(toTree, settings.east) < 0.f && dot(toTree, south) * side > 0.f;
}

void FinaleCrane::update(const Settings& settings,
                         const Target& target,
                         const LookInput& look,
                         float dt)
{
    const auto& s = settings.finale;

    time += dt;
    pip.update(target.position, 1.2f, dt);

    auto framing = frame(settings);
    yaw.update(framing.yaw, 2.f, dt);
    pitch.update(framing.pitch, 2.f, dt);

    auto nudged = [&](float goal, float delta, float limit)
    { return std::clamp(goal + delta * 0.35f, -limit, limit) * std::exp(-0.4f * dt); };

    nudgeYawGoal = nudged(nudgeYawGoal, look.yawDelta, s.nudgeYaw);
    nudgePitchGoal = nudged(nudgePitchGoal, look.pitchDelta, s.nudgePitch);
    nudgeYaw.update(nudgeYawGoal, 4.f, dt);
    nudgePitch.update(nudgePitchGoal, 4.f, dt);
}

FinaleCrane::Framing FinaleCrane::frame(const Settings& settings) const
{
    const auto& s = settings.finale;

    auto south = cross(settings.east, {0.f, 1.f, 0.f});
    auto fromHeart = pip.value - settings.heart;
    auto outward = std::max(dot(fromHeart, south) * side, 0.f);

    auto swing = lerp(s.leastSwing, s.mostSwing, smoothstep(0.f, 12.f, outward));
    auto drift = s.driftSwing * std::sin(twoPi * time / s.driftSwingSeconds);

    // Beside the tree it keeps its distance and drifts away from it.
    swing = isOnTheTreesSide(settings) ? s.leastSwing - drift : swing + drift;

    auto eye = settings.heart - settings.east * (s.radius * std::cos(swing))
               + south * (s.radius * std::sin(swing) * side);

    auto toPip = std::hypot(pip.value.x - eye.x, pip.value.z - eye.z);
    auto height = lerp(s.heightNearPip, s.height, smoothstep(9.f, 18.f, toPip));
    eye.y = settings.heart.y + height
            + s.driftRise * (1.f - std::exp(-time / s.driftRiseSeconds));

    auto eastYaw = headingOf(settings.east);
    auto bearingTo = [&](const Vec3& point)
    { return angleDifference(eastYaw, headingOf(point - eye)); };

    // The sunrise is at bearing 0. It and the Heart always stay in; Pip as far
    // as those allow.
    auto heart = bearingTo(settings.heart);
    auto pipBearing = bearingTo(pip.value);
    auto left = std::max({0.f, heart, pipBearing});
    auto right = std::min({0.f, heart, pipBearing});
    constexpr auto halfWidth = radians(33.f);
    auto centre = std::clamp(0.5f * (left + right),
                             std::max(0.f, heart) - halfWidth,
                             std::min(0.f, heart) + halfWidth);

    auto feet = elevationOf(pip.value - eye) - radians(3.f);
    auto tilt = std::clamp(
        0.5f * (feet + s.sunElevation), radians(-13.f), radians(-3.f));

    return {.eye = eye, .yaw = eastYaw + centre, .pitch = tilt};
}

View FinaleCrane::view(const Settings& settings) const
{
    const auto& s = settings.finale;

    return {.eye = frame(settings).eye,
            .yaw = yaw.value + nudgeYaw.value,
            .pitch = pitch.value + nudgePitch.value,
            .distance = s.radius,
            .fovDegrees = s.fovDegrees};
}
} // namespace Litho::Camera
