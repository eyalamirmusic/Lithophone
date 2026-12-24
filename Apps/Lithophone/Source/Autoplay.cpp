#include "Autoplay.h"
#include "Ending.h"

#include <litho_Core/Layout.h>

#include <algorithm>
#include <cmath>

namespace Litho
{
namespace
{
using Game::Phase;

// Long enough to see the title, and later the end card, in full.
constexpr auto titleSeconds = 5.f;
constexpr auto endSeconds = Ending::longest + 2.5f;

// Clear of the pool on one side and the stones on the other.
constexpr auto trackRadius = 10.2f;
constexpr auto lookoutRadius = 15.f;

// In front of a boss, at an easy arm's and mallet's length.
constexpr auto strikeDistance = 1.f;

constexpr auto arrivedWithin = 0.25f;
constexpr auto trackLead = 0.4f;
constexpr auto cameraTurn = 2.6f;

Vec2 flat(const Vec3& vector)
{
    return {vector.x, vector.z};
}

Vec2 onRing(float azimuth, float radius)
{
    return flat(fromAzimuth(azimuth, radius));
}

float yawToward(const Vec2& direction)
{
    return std::atan2(direction.x, direction.y);
}

// Bends a heading round any stone that stands in its way.
Vec2 roundTheStones(const Vec2& position, Vec2 heading, float distanceToGo)
{
    constexpr auto clearance = 1.05f;
    constexpr auto lookAhead = 2.4f;

    for (const auto& stone: stones())
    {
        auto toStone = flat(stone.position) - position;
        auto ahead = dot(toStone, heading);

        if (ahead <= 0.f || ahead > std::min(lookAhead, distanceToGo))
            continue;

        auto side = Vec2 {-heading.y, heading.x};
        auto offset = dot(toStone, side);

        if (std::abs(offset) < clearance)
        {
            auto bend = (clearance - std::abs(offset)) / clearance;
            auto away = offset > 0.f ? -1.f : 1.f;
            heading = normalize(heading + side * (away * 1.5f * bend));
        }
    }

    return heading;
}
} // namespace

Controls Autoplay::step(const Snapshot& now, float cameraYaw, float dt)
{
    clock += dt;
    sinceStrike += dt;
    heading = {};

    auto controls = Controls {};
    auto lookAt = Vec2 {};
    const auto& progress = now.progress;

    if (progress.phase == Phase::Title)
    {
        controls.start = clock >= titleSeconds;
        return controls;
    }

    // Having struck the last note he stays and watches, with the controls let go, or
    // the camera would come back to him at once.
    auto hasFinished = progress.phase == Phase::Finale
                       || (progress.phase == Phase::RoundComplete
                           && progress.round + 1 == progress.roundCount);

    if (hasFinished && destination.empty())
        return controls;

    if (auto detour = detours.step(now, dt))
        follow(*detour, now, controls);
    else if (!destination.empty())
        visit(now, controls);
    else if (progress.phase == Phase::Responding
             && progress.answered < (int) progress.phrase.size())
    {
        auto stone = progress.phrase[(std::size_t) progress.answered];
        answer(now, stone, controls);
        lookAt = flat(stones()[(std::size_t) stone].position);
    }
    else if (progress.phase == Phase::FreePlay)
    {
        if (progress.phaseTime < endSeconds)
            return controls;

        auto stone = strikes % Layout::stoneCount;
        answer(now, stone, controls);
        lookAt = flat(stones()[(std::size_t) stone].position);
    }
    else if (sinceStrike > 0.6f)
        waitForTheCall(now);

    controls.jump = detours.takeJump();
    freeItself(now.pip, controls, dt);

    auto forward = Vec2 {std::sin(cameraYaw), std::cos(cameraYaw)};
    auto right = Vec2 {-forward.y, forward.x};
    controls.move = {dot(heading, right), dot(heading, forward)};

    auto wantedYaw = yawToward(lookAt - flat(now.pip.position));
    auto turn = angleDifference(cameraYaw, wantedYaw) * approachAmount(3.f, dt);
    controls.look.x = -std::clamp(turn, -cameraTurn * dt, cameraTurn * dt);
    return controls;
}

void Autoplay::follow(const AutoplayDetours::Wish& wish,
                      const Snapshot& now,
                      Controls& controls)
{
    if (wish.stone)
        answer(now, *wish.stone, controls);
    else if (wish.place)
        goTo(*wish.place, now.pip);
    else
        heading = wish.heading;

    if (wish.strike)
    {
        controls.strike = true;
        sinceStrike = 0.f;
    }
}

void Autoplay::answer(const Snapshot& now, int stone, Controls& controls)
{
    // The mallet lands 0.2 s after the press, and only then does the answer count.
    if (sinceStrike < 0.6f)
        return;

    const auto& boss = bosses[(std::size_t) stone];
    auto place = flat(boss.position + boss.normal * strikeDistance);

    if (length(place - flat(now.pip.position)) > arrivedWithin)
    {
        goTo(place, now.pip);
        return;
    }

    controls.strike = true;
    sinceStrike = 0.f;
    ++strikes;
}

// Between two stones and outside their ring, to see them all.
void Autoplay::waitForTheCall(const Snapshot& now)
{
    const auto& progress = now.progress;

    constexpr auto spacing = twoPi / (float) Layout::stoneCount;
    auto nearest = std::round(azimuthOf(now.pip.position) / spacing) * spacing;
    auto place = onRing(nearest, lookoutRadius);

    if (length(place - flat(now.pip.position)) > 0.5f)
        goTo(place, now.pip);
}

// Round and round in the pool, or to the chimes to strike the ground by them.
void Autoplay::visit(const Snapshot& now, Controls& controls)
{
    constexpr auto chimesRadius = Layout::chimeTreeRadius - 1.3f;

    auto position = flat(now.pip.position);

    if (destination == "pool")
    {
        auto next = onRing(azimuthOf(now.pip.position) + 0.5f, 4.6f);
        heading = normalize(next - position);
        return;
    }

    auto place = onRing(Layout::chimeTreeAzimuth, chimesRadius);

    if (length(place - position) > arrivedWithin)
        goTo(place, now.pip);
    else if (sinceStrike > 4.f)
    {
        controls.strike = true;
        sinceStrike = 0.f;
    }
}

void Autoplay::goTo(const Vec2& place, const PipState& pip)
{
    auto position = flat(pip.position);
    auto here = azimuthOf(pip.position);
    auto around =
        angleDifference(here, azimuthOf(Vec3 {place.x, 0.f, place.y}));

    auto next = place;

    if (std::abs(around) > trackLead)
        next = onRing(here + std::copysign(trackLead, around), trackRadius);

    auto way = next - position;
    auto left = length(way);

    if (left < 1e-3f)
        return;

    heading = roundTheStones(position, way * (1.f / left), left);

    // Slows down so as not to run past the place.
    heading = heading * std::clamp(left / 0.8f, 0.25f, 1.f);
}

void Autoplay::freeItself(const PipState& pip, Controls& controls, float dt)
{
    auto wanted = length(heading) * Pip::runSpeed;
    auto speed = length(flat(pip.velocity));
    auto isHeldUp = wanted > 0.5f && speed < 0.2f * wanted;
    stuckFor = isHeldUp ? stuckFor + dt : 0.f;

    if (stuckFor > 0.7f)
    {
        stuckFor = 0.f;
        escapingFor = 0.6f;
        escapeSide = -escapeSide;
        controls.jump = true;
    }

    if (escapingFor > 0.f && wanted > 0.f)
    {
        escapingFor -= dt;
        heading = Vec2 {-heading.y, heading.x} * escapeSide - heading * 0.4f;
    }
}
} // namespace Litho
