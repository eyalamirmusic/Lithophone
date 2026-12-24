#include "SkyTransition.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace Litho::Render
{
using namespace EACPModels;

namespace
{
constexpr auto longestTransition = 2.5f;

float angleBetween(const Vec3& a, const Vec3& b)
{
    auto apart = length(normalize(a) - normalize(b));
    return 2.f * std::asin(std::min(apart * 0.5f, 1.f));
}

// The least a change should take, so that a jump reads as weather and not as a
// cut. The small steps of a drifting target come out shorter than a frame.
float secondsFor(const SkyTransition::Settings& from,
                 const SkyTransition::Settings& to)
{
    auto turn = std::max(angleBetween(from.towardSun, to.towardSun),
                         angleBetween(from.towardMoon, to.towardMoon));
    auto air = std::abs(from.overcast - to.overcast)
               + 0.2f * std::abs(from.turbidity - to.turbidity);
    return std::min(7.f * turn + air, longestTransition);
}
} // namespace

void SkyTransition::jumpTo(const Settings& settings)
{
    shown.set(settings);
    to = shown;
    wanted = settings;
    newest = settings;
    isBuilding = false;
    isFinished = false;
    isMoving = false;
}

bool SkyTransition::advance(float seconds)
{
    if (isFinished && !isMoving)
        takeFinished();

    buildPart(seconds);
    return moveOn(seconds);
}

bool SkyTransition::isSettled() const
{
    return !isBuilding && !isFinished && !isMoving && newest == wanted;
}

void SkyTransition::takeFinished()
{
    secondsOnTheWay =
        std::max(secondsBuilding, secondsFor(to.getSettings(), next.getSettings()));
    std::swap(from, to);
    std::swap(to, next);
    secondsMoved = 0.f;
    isFinished = false;
    isMoving = true;
}

void SkyTransition::buildPart(float seconds)
{
    if (!isBuilding && !isFinished && newest != wanted)
    {
        next.begin(wanted);
        newest = wanted;
        secondsBuilding = 0.f;
        isBuilding = true;
    }

    if (!isBuilding)
        return;

    secondsBuilding += seconds;
    isFinished = next.advance();
    isBuilding = !isFinished;
}

bool SkyTransition::moveOn(float seconds)
{
    if (!isMoving || seconds <= 0.f)
        return false;

    // Half a frame short of the end is the end, whatever rounding says.
    secondsMoved += seconds;
    isMoving = secondsMoved + 0.5f * seconds < secondsOnTheWay;
    shown.setBetween(from, to, isMoving ? secondsMoved / secondsOnTheWay : 1.f);
    return true;
}
} // namespace Litho::Render
