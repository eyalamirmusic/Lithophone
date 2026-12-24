#include "PipAnimator.h"

#include <litho_Core/Layout.h>

namespace Litho
{
namespace
{
using Anim::EventType;
using Anim::Mood;
using Game::Phase;

// The feet that come down with a landing are part of its sound.
constexpr auto landingSeconds = 0.1f;

// After a round: the swing's end, then to the camera for the cheer, and round to
// where the sky has grown lighter.
constexpr auto cheerFrom = 0.3f;
constexpr auto cheerUntil = 2.4f;

// How long the Heart's light holds him in the finale before he turns to the sunrise.
constexpr auto marvelUntil = 4.7f;

// How far his body and his gaze come round from the Heart to the camera, which looks
// at it over his shoulder: enough to see his face.
constexpr auto bodyShare = 0.66f;
constexpr auto gazeShare = 0.56f;

// How long he goes on watching the sunrise once he is free to play.
constexpr auto sunriseWatch = 9.f;

Anim::AnimatorSettings settings()
{
    auto result = Anim::AnimatorSettings {};
    result.seed = 4;
    result.ground = [](float x, float z)
    { return Anim::GroundPoint {groundHeight(x, z), groundNormal(x, z)}; };
    return result;
}

Vec3 singingPart(int index)
{
    const auto& stone = stoneOrHeart(index);
    return stone.position + Vec3 {0.f, stone.height * 0.6f, 0.f};
}

Vec3 easternGap()
{
    return fromAzimuth(
        Layout::gapAzimuth, Layout::gapSaddleRadius, Layout::gapSaddleHeight + 4.f);
}

Mood moodIn(Phase phase)
{
    switch (phase)
    {
        case Phase::Responding:
            return Mood::Focused;
        case Phase::Wrong:
            return Mood::Sad;
        case Phase::Finale:
            return Mood::Awed;
        case Phase::RoundComplete:
        case Phase::FreePlay:
            return Mood::Happy;
        case Phase::Title:
        case Phase::Intro:
        case Phase::Calling:
            return Mood::Neutral;
    }

    return Mood::Neutral;
}

Surface surfaceUnder(const Vec3& foot, const PipState& body)
{
    auto standsOnSomething = body.isGrounded && body.surface == Surface::Stone
                             && foot.y > groundHeight(foot.x, foot.z) + 0.05f;
    return standsOnSomething ? Surface::Stone : surfaceAt(foot.x, foot.z);
}
} // namespace

PipAnimator::PipAnimator()
{
    reset(Layout::playerStart(), Layout::playerStartYaw);
}

void PipAnimator::reset(const Vec3& position, float yaw)
{
    animator.emplace(settings());
    animator->reset(position, yaw);
    currentFootfalls.clear();
    hasLandedStrike = false;
    lookAt = {};
    phase = Phase::Title;
    lastSung = -1;
    sinceLanding = 1.f;
    readPose();
}

void PipAnimator::turnTo(const Vec3& point)
{
    lookAt = point;
    animator->setFacing(point);
}

void PipAnimator::cheer(float time, float cameraYaw)
{
    if (isMoving || time < cheerFrom)
        return;

    if (time < cheerUntil)
        turnTo(standsAt - Anim::forwardOf(cameraYaw) * 5.f + Vec3 {0.f, 1.3f, 0.f});
    else
        turnTo(easternGap());
}

void PipAnimator::marvel(float time, float cameraYaw)
{
    if (time > marvelUntil)
        return turnTo(easternGap());

    auto offset = heart().position - standsAt;
    auto away = std::hypot(offset.x, offset.z);
    auto heading = std::atan2(offset.x, offset.z);
    auto toCamera = angleDifference(heading, cameraYaw + pi);
    auto crown = Vec3 {0.f, offset.y + Layout::heartHeight, 0.f};

    auto toward = [&](float share)
    { return standsAt + Anim::forwardOf(heading + share * toCamera) * away + crown; };

    lookAt = toward(gazeShare);
    animator->setFacing(toward(bodyShare));
}

void PipAnimator::act(const Progress& progress, float cameraYaw)
{
    if (progress.phase != phase)
        enter(progress.phase);

    if (progress.wrongNote)
        animator->startle();

    if (progress.singingStone >= 0)
        lastSung = progress.singingStone;

    lookAt = {};
    animator->setFacing({});
    auto listeningTo = std::optional<Vec3> {};

    switch (phase)
    {
        case Phase::Title:
        case Phase::Intro:
            lookAt = singingPart(Layout::heartIndex);
            break;
        case Phase::Calling:
            listeningTo =
                singingPart(lastSung >= 0 ? lastSung : Layout::heartIndex);
            break;
        case Phase::Finale:
            marvel(progress.phaseTime, cameraYaw);
            break;
        case Phase::RoundComplete:
            cheer(progress.phaseTime, cameraYaw);
            break;
        case Phase::FreePlay:
            if (!isMoving && progress.phaseTime < sunriseWatch)
                lookAt = easternGap();

            break;
        case Phase::Responding:
        case Phase::Wrong:
            break;
    }

    animator->setListening(listeningTo);
}

void PipAnimator::enter(Phase next)
{
    phase = next;
    lastSung = -1;
    animator->setMood(moodIn(phase));

    if (phase == Phase::RoundComplete)
        animator->celebrate();
}

void PipAnimator::strike(const Vec3& target)
{
    animator->startStrike(target);
}

void PipAnimator::step(const PipState& body, float dt)
{
    animator->update({.position = body.position,
                      .velocity = body.velocity,
                      .grounded = body.isGrounded,
                      .lookAt = lookAt},
                     dt);
    standsAt = body.position;
    isMoving = length(Anim::flat(body.velocity)) > 0.3f;
    readEvents(body, dt);
    readPose();
}

void PipAnimator::readEvents(const PipState& body, float dt)
{
    currentFootfalls.clear();
    hasLandedStrike = false;
    sinceLanding += dt;

    auto add = [&](Footfall::Kind kind, const Anim::Event& event)
    {
        currentFootfalls.push_back({kind,
                                    event.position,
                                    surfaceUnder(event.position, body),
                                    event.intensity});
    };

    for (const auto& event: animator->events())
    {
        switch (event.type)
        {
            case EventType::StrikeImpact:
                hasLandedStrike = true;
                break;
            case EventType::TakeOff:
                add(Footfall::Kind::TakeOff, event);
                break;
            case EventType::Landing:
                add(Footfall::Kind::Landing, event);
                sinceLanding = 0.f;
                break;
            case EventType::FootDownLeft:
            case EventType::FootDownRight:
                if (sinceLanding > landingSeconds)
                    add(Footfall::Kind::Step, event);

                break;
        }
    }
}

void PipAnimator::readPose()
{
    currentPose.joints = animator->localPose();
    currentPose.lantern = animator->lanternPosition();
    currentPose.malletFace = animator->malletFacePosition();
    currentPose.facingYaw = animator->facingYaw();
    currentPose.eyeGlow = animator->eyeGlow();
}
} // namespace Litho
