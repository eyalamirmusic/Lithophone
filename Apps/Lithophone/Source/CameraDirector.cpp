#include "CameraDirector.h"

#include <litho_Core/Layout.h>

#include <cmath>
#include <utility>

namespace Litho
{
namespace
{
using Camera::Mode;
using Game::Phase;

// The intro: down to Pip, a beat with him, and round behind him, all in the six
// seconds that the phase lasts.
constexpr auto approachSeconds = 2.9f;
constexpr auto portraitUntil = 3.7f;
constexpr auto swingSeconds = 2.2f;

constexpr auto titleSeconds = 5.f;
constexpr auto overlookSeconds = 1.7f;
constexpr auto answerSeconds = 1.3f;
constexpr auto quickBlend = 0.6f;

// Round to Pip's face; the rest of the finale is the rig's own move. Its last beat,
// the sunrise, is the player's to leave.
constexpr auto reactionSeconds = 2.8f;
constexpr auto lastBeatFrom = 10.5f;

// Back to Pip under the end card, there before it fades, or when the player asks.
constexpr auto returnSeconds = 7.f;
constexpr auto takeBackSeconds = 2.6f;

constexpr auto sunriseWeight = 0.4f;
constexpr auto sunriseHeight = 5.f;

constexpr auto stoneKick = 0.65f;
constexpr auto groundKick = 0.28f;
constexpr auto finaleKick = 0.6f;

constexpr auto rumbleSeconds = 4.f;
constexpr auto rumbleAngle = radians(0.8f);
constexpr auto rumbleTravel = 0.05f;

// An intro begins as the title and takes off from there.
Mode openingMode(Phase phase)
{
    switch (phase)
    {
        case Phase::Title:
        case Phase::Intro:
            return Mode::Title;
        case Phase::Calling:
            return Mode::Overlook;
        case Phase::Finale:
            return Mode::Climax;
        case Phase::FreePlay:
            return Mode::Finale;
        default:
            return Mode::Follow;
    }
}

Camera::Settings settingsWith(const std::vector<Camera::Obstacle>& obstacles)
{
    auto result = Camera::Settings::forHollow();
    result.obstacles = obstacles;
    result.obstacles.push_back(Camera::Settings::treeTrunk());
    return result;
}

Camera::Target targetFor(const PipState& pip)
{
    return {.position = pip.position,
            .velocity = pip.velocity,
            .facingYaw = pip.yaw,
            .grounded = pip.isGrounded};
}
} // namespace

CameraDirector::CameraDirector(const std::vector<Camera::Obstacle>& obstacles)
    : settings(settingsWith(obstacles))
    , rig(settings)
{
}

void CameraDirector::reset(const Snapshot& now)
{
    shot = openingMode(now.progress.phase);
    isTakenBack = false;
    recentLook = 0.f;
    rig =Camera::Rig {settings, shot};
    rig.update(targetFor(now.pip), {}, 0.f);
    shown = rig.pose();
    rumbleTime = -1.f;
}

void CameraDirector::step(const Snapshot& now, const Vec2& look, float dt)
{
    giveBack(now, look, dt);
    cutTo(shotFor(now));
    aim(now.progress);
    shake(now.events);

    // Looking right is a falling yaw, as yaw turns from +Z toward +X.
    rig.update(targetFor(now.pip), {-look.x, look.y}, dt);

    if (rumbleTime >= 0.f)
        rumbleTime = rumbleTime + dt < rumbleSeconds ? rumbleTime + dt : -1.f;

    shown = portraitBearing ? portraitOf(now.pip) : rumbling(rig.pose());
}

Camera::Pose CameraDirector::portraitOf(const PipState& pip) const
{
    auto away = Camera::headingVector(pip.yaw - *portraitBearing);
    return {.eye = pip.position + away * 2.6f + Vec3 {0.f, 0.85f, 0.f},
            .lookAt = pip.position + Vec3 {0.f, 0.60f, 0.f},
            .verticalFovDegrees = 32.f};
}

Mode CameraDirector::shotFor(const Snapshot& now) const
{
    switch (now.progress.phase)
    {
        case Phase::Title:
            return Mode::Title;
        case Phase::Intro:
            return now.progress.phaseTime < portraitUntil ? Mode::Portrait
                                                          : Mode::Intro;
        case Phase::Calling:
            return Mode::Overlook;
        case Phase::Finale:
            return isTakenBack ? Mode::Follow : Mode::Climax;
        default:
            return Mode::Follow;
    }
}

// In the finale's last beat and under the end card, to a player who moves or looks.
void CameraDirector::giveBack(const Snapshot& now, const Vec2& look, float dt)
{
    const auto& progress = now.progress;

    if (progress.phase != Phase::FreePlay
        && (progress.phase != Phase::Finale || progress.phaseTime < lastBeatFrom))
    {
        isTakenBack = false;
        recentLook = 0.f;
        return;
    }

    if (isTakenBack)
        return;

    recentLook = recentLook * std::exp(-3.f * dt) + length(look);
    auto velocity = now.pip.velocity;
    velocity.y = 0.f;
    isTakenBack = length(velocity) > 0.5f || recentLook > radians(1.5f);

    // In free play it is on its way to him already.
    if (isTakenBack)
        rig.hurry(takeBackSeconds);
}

// Blends, unless the shot is on already.
void CameraDirector::cutTo(Mode next)
{
    if (next == shot)
        return;

    auto previous = std::exchange(shot, next);

    switch (shot)
    {
        case Mode::Title:
            rig.setMode(shot, titleSeconds);
            break;
        case Mode::Portrait:
            rig.setMode(shot, approachSeconds);
            break;
        case Mode::Intro:
            rig.setMode(shot, swingSeconds);
            break;
        case Mode::Overlook:
            rig.setMode(shot, overlookSeconds);
            break;
        case Mode::Finale:
        case Mode::Climax:
            rig.setMode(shot, reactionSeconds);
            rig.addShake(finaleKick);
            rumbleTime = 0.f;
            break;
        case Mode::Follow:
        {
            auto wasEnding = previous == Mode::Finale || previous == Mode::Climax;
            rig.setMode(shot,
                        wasEnding ? (isTakenBack ? takeBackSeconds : returnSeconds)
                        : previous == Mode::Overlook ? answerSeconds
                                                     : quickBlend);
            break;
        }
    }
}

void CameraDirector::aim(const Progress& progress)
{
    if (progress.phase == Phase::RoundComplete)
        rig.setFocus(fromAzimuth(Layout::gapAzimuth,
                                 Layout::gapSaddleRadius,
                                 sunriseHeight),
                     sunriseWeight);
    else if (progress.phase != Phase::Calling)
        rig.setFocus({});
    else if (progress.singingStone >= 0)
    {
        // Stays through the gaps between notes, until the call ends.
        const auto& stone = stoneOrHeart(progress.singingStone);
        auto middle = Vec3 {0.f, 0.6f * stone.height, 0.f};
        rig.setFocus(stone.position + middle);
    }
}

void CameraDirector::shake(const PlayerEvents& events)
{
    if (!events.strike)
        return;

    auto kick = events.strike->stone >= 0 ? stoneKick : groundKick;
    rig.addShake(kick * lerp(0.6f, 1.f, saturate(events.strike->strength)));
}

// Slower and longer than the rig's own shake.
Camera::Pose CameraDirector::rumbling(const Camera::Pose& pose) const
{
    if (rumbleTime < 0.f)
        return pose;

    auto left = 1.f - rumbleTime / rumbleSeconds;
    auto strength = smoothstep(0.f, 0.3f, rumbleTime) * left * left;

    auto sway = [&](float cyclesPerSecond, float phaseShift)
    {
        auto turn = twoPi * cyclesPerSecond * rumbleTime + phaseShift;
        return strength
               * (0.65f * std::sin(turn) + 0.35f * std::sin(1.73f * turn + 1.f));
    };

    auto view = pose.lookAt - pose.eye;
    auto right = Camera::rightVector(Camera::headingOf(view));
    auto up = Vec3 {0.f, 1.f, 0.f};
    auto reach = length(view) * rumbleAngle;

    auto result = pose;
    result.eye += right * (sway(2.3f, 0.f) * rumbleTravel)
                  + up * (sway(3.1f, 2.f) * rumbleTravel);
    result.lookAt +=
        right * (sway(2.7f, 4.f) * reach) + up * (sway(3.4f, 1.f) * reach);
    return result;
}
} // namespace Litho
