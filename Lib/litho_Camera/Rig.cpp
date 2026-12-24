#include "Rig.h"

#include <algorithm>
#include <utility>

namespace Litho::Camera
{
namespace
{
constexpr auto stepsPerSecond = 120.f;

// Swinging round a centre closer than this would whip the view about.
constexpr auto closestSwing = 6.f;
constexpr auto closestSwingAboutPip = 0.8f;
constexpr auto closestSwingAboutHeart = 4.f;

Target between(const Target& from, const Target& to, float amount)
{
    auto result = to;
    result.position = lerp(from.position, to.position, amount);
    result.velocity = lerp(from.velocity, to.velocity, amount);
    return result;
}

bool followsPip(Mode mode)
{
    return mode == Mode::Follow || mode == Mode::Intro;
}
} // namespace

Rig::Rig(Settings settingsToUse, Mode startMode)
    : settings(std::move(settingsToUse))
    , currentMode(startMode)
{
    title.reset(settings.title.startAzimuth);
}

void Rig::setMode(Mode newMode, float blendSeconds)
{
    requested = Request {newMode, std::max(blendSeconds, settings.shortestBlend)};
}

void Rig::hurry(float seconds)
{
    hurried = std::max(seconds, settings.shortestBlend);
}

void Rig::setFocus(const std::optional<Vec3>& point, float weight)
{
    focus = {point, weight};
}

void Rig::addShake(float amount)
{
    shake.add(amount);
}

void Rig::start(const Target& target)
{
    started = true;
    lastTarget = target;

    if (currentMode != Mode::Title)
        resetMode(currentMode, target);

    ideal = modeView();
    idealBefore = ideal;
    placed = ideal;
    currentPose = placed.toPose();
}

void Rig::update(const Target& target, const LookInput& look, float dt)
{
    if (!started)
        start(target);

    if (dt <= 0.f)
        return;

    dt = std::min(dt, 0.25f);

    auto steps = std::max(1, (int) std::ceil(dt * stepsPerSecond - 0.01f));
    auto share = 1.f / (float) steps;
    auto lookShare = LookInput {look.yawDelta * share, look.pitchDelta * share};
    auto from = lastTarget;

    for (auto i = 1; i <= steps; ++i)
        step(between(from, target, (float) i * share), lookShare, dt * share);

    currentPose = shake.applyTo(settings.shake, placed).toPose();
}

void Rig::step(const Target& target, const LookInput& look, float dt)
{
    auto heading = currentMode == Mode::Intro && transition.active() ? LookInput {}
                                                                     : look;

    if (requested && requested->mode != currentMode)
        changeMode(*requested, lastTarget, target, heading, dt);
    else if (hurried && transition.remaining() > *hurried)
        changeMode({currentMode, *hurried}, lastTarget, target, heading, dt);
    else
        updateMode(target, heading, dt);

    requested.reset();
    hurried.reset();

    idealBefore = std::exchange(ideal, transition.apply(modeView(), dt));
    lastStep = dt;
    lastTarget = target;
    placed = placeClear(dt);
    shake.update(settings.shake, dt);
}

// Still looks at the same point from wherever the eye ends up.
View Rig::placeClear(float dt)
{
    // A spring, as a new move may cut another one short. The climax finds its own way
    // past the stone that Pip is standing at, rather than over it.
    auto landing = currentMode == Mode::Climax
                       ? 1.f
                       : smoothstep(0.6f, 0.9f, transition.progress());
    lift.update(1.f - landing, 6.f, dt);
    auto wanted = liftOver(settings, ideal.eye, saturate(lift.value));

    auto result = ideal;
    result.eye = clearance.update(settings, wanted, dt);

    auto look = ideal.toPose().lookAt - result.eye;
    result.yaw = headingOf(look);
    result.pitch = elevationOf(look);
    result.distance = length(look);
    return result;
}

void Rig::changeMode(const Request& change,
                     const Target& before,
                     const Target& target,
                     const LookInput& look,
                     float dt)
{
    auto from = Motion {idealBefore, ideal, lastStep};
    auto wasPortrait = currentMode == Mode::Portrait;
    auto wasClimax = currentMode == Mode::Climax;

    auto goesOn = change.mode == currentMode
                  || (followsPip(currentMode) && followsPip(change.mode));

    if (!goesOn)
        resetMode(change.mode, before);

    currentMode = change.mode;

    auto to = Motion {.before = modeView(), .step = dt};
    updateMode(target, look, dt);
    to.now = modeView();

    // To and from the portrait the move is about Pip, who never leaves the frame.
    auto isCloseUp = change.mode == Mode::Portrait || change.mode == Mode::Climax;
    auto isAboutPip = isCloseUp || wasPortrait;
    auto centre = isAboutPip ? target.position : settings.heart;

    auto fromCentre = [&](const View& view)
    { return std::hypot(view.eye.x - centre.x, view.eye.z - centre.z); };

    auto nearest = std::min(fromCentre(from.now), fromCentre(to.now));
    auto around = isAboutPip ? nearest > closestSwingAboutPip
                  : change.mode == Mode::Follow
                      ? (wasClimax || goesOn) && nearest > closestSwingAboutHeart
                            && crossesTheHeart(from.now.eye, to.now.eye)
                      : nearest > closestSwing;

    // Down to Pip from afar, the way is over the Heart and the stones.
    auto arch = isCloseUp ? 2.3f * smoothstep(5.f, 14.f, fromCentre(from.now)) : 0.f;

    auto theLongWay = change.mode == Mode::Climax
                      && shouldGoTheLongWay(centre, from.now.eye, to.now.eye);

    transition.begin(from, to, change.seconds, centre, around, arch, theLongWay);
}

// Whether a stone stands in the short way round the centre, and none in the other.
bool Rig::shouldGoTheLongWay(const Vec3& centre,
                             const Vec3& from,
                             const Vec3& to) const
{
    auto start = azimuthOf(from - centre);
    auto swing = angleDifference(start, azimuthOf(to - centre));

    if (std::abs(swing) < radians(100.f))
        return false;

    auto reach = std::max(std::hypot(from.x - centre.x, from.z - centre.z),
                          std::hypot(to.x - centre.x, to.z - centre.z));
    auto isShortBlocked = false;
    auto isLongBlocked = false;

    for (const auto& obstacle: settings.obstacles)
    {
        auto toObstacle = obstacle.base - centre;

        if (std::hypot(toObstacle.x, toObstacle.z) > reach + obstacle.radius)
            continue;

        auto along =
            angleDifference(start, azimuthOf(toObstacle)) * std::copysign(1.f, swing);
        auto isOnShortWay = along > 0.f && along < std::abs(swing);
        (isOnShortWay ? isShortBlocked : isLongBlocked) = true;
    }

    return isShortBlocked && !isLongBlocked;
}

bool Rig::crossesTheHeart(const Vec3& from, const Vec3& to) const
{
    constexpr auto room = 4.5f;

    auto way = Vec3 {to.x - from.x, 0.f, to.z - from.z};
    auto toHeart = Vec3 {settings.heart.x - from.x, 0.f, settings.heart.z - from.z};
    auto along = saturate(dot(toHeart, way) / std::max(dot(way, way), 0.01f));
    return length(toHeart - way * along) < room;
}

void Rig::resetMode(Mode newMode, const Target& target)
{
    switch (newMode)
    {
        case Mode::Title:
            title.reset(azimuthOf(ideal.eye - settings.heart));
            break;
        case Mode::Intro:
        case Mode::Follow:
        {
            // After the climax only for a Pip on the move, who is steered by it.
            auto isMoving = std::hypot(target.velocity.x, target.velocity.z) > 0.5f;
            auto keepsHeading = started
                                && (currentMode == Mode::Finale
                                    || currentMode == Mode::Overlook
                                    || (currentMode == Mode::Climax && isMoving));
            follow.reset(
                settings, target, keepsHeading ? ideal.yaw : target.facingYaw);
            break;
        }
        case Mode::Finale:
            finale.reset(settings, target);
            break;
        case Mode::Portrait:
            portrait.reset(target);
            break;
        case Mode::Overlook:
            overlook.reset(settings, target, started ? ideal.yaw : target.facingYaw);
            break;
        case Mode::Climax:
            climax.reset(settings, target);
            break;
    }
}

void Rig::updateMode(const Target& target, const LookInput& look, float dt)
{
    switch (currentMode)
    {
        case Mode::Title:
            title.update(settings, dt);
            break;
        case Mode::Intro:
        case Mode::Follow:
            follow.update(settings, target, look, focus, dt);
            break;
        case Mode::Finale:
            finale.update(settings, target, look, dt);
            break;
        case Mode::Portrait:
            portrait.update(target, dt);
            break;
        case Mode::Overlook:
            overlook.update(settings, target, look, focus, dt);
            break;
        case Mode::Climax:
            climax.update(settings, target, look, dt);
            break;
    }
}

View Rig::modeView() const
{
    switch (currentMode)
    {
        case Mode::Title:
            return title.view(settings);
        case Mode::Finale:
            return finale.view(settings);
        case Mode::Portrait:
            return portrait.view(settings);
        case Mode::Overlook:
            return overlook.view(settings);
        case Mode::Climax:
            return climax.view(settings);
        default:
            return follow.view(settings);
    }
}
} // namespace Litho::Camera
