#include "Resolution.h"

#include <algorithm>
#include <cmath>

namespace Litho::Render
{
namespace
{
// Between the two the scale stays: the median has to leave the band for good.
constexpr auto over = SceneScaleController::budgetMilliseconds * 1.12;
constexpr auto farOver = SceneScaleController::budgetMilliseconds * 1.6;
constexpr auto predictedUnder = SceneScaleController::budgetMilliseconds * 0.85;

constexpr auto windowsToGoDown = 2;
constexpr auto windowsToGoUp = 8;
constexpr auto settlingFrames = 20;

// A step down must save this share. A processor with little to do slows its
// clock, and there fewer pixels take as long as before.
constexpr auto leastSaving = 0.04;
constexpr auto windowsWithoutDown = 40;

// After a step up that proved too much.
constexpr auto windowsWithoutUp = 80;
constexpr auto windowsToProveUp = 12;
} // namespace

Quality qualityForDevice(std::string_view name)
{
    constexpr auto family = std::string_view {"Apple M"};
    auto found = name.find(family);

    if (found == std::string_view::npos)
        return Quality::High;

    auto generation = 0;

    for (auto digit: name.substr(found + family.size()))
    {
        if (digit < '0' || digit > '9')
            break;

        generation = generation * 10 + (digit - '0');
    }

    auto has = [&](std::string_view word)
    { return name.find(word) != std::string_view::npos; };

    auto isLarge = has("Max") || has("Ultra");

    // Rays are traced in hardware from the third generation on.
    if (generation >= 3)
        return isLarge || has("Pro") ? Quality::High : Quality::Medium;

    return isLarge ? Quality::Medium : Quality::Low;
}

int defaultDrawableHeight(Quality quality)
{
    return tracesReflections(quality) ? 1440 : 1080;
}

float drawableScale(float viewHeight, int tallest)
{
    if (tallest <= 0 || viewHeight <= (float) tallest)
        return 1.f;

    return std::max((float) tallest / viewHeight, 0.25f);
}

float startingSceneScale(Quality quality, int drawableHeight)
{
    auto lines = quality == Quality::High     ? 1080.f
                 : quality == Quality::Medium ? 1008.f
                 : quality == Quality::Low    ? 900.f
                                              : 720.f;

    if (drawableHeight <= 0)
        return 1.f;

    return std::clamp(lines / (float) drawableHeight, smallestSceneScale, 1.f);
}

SceneScaleController::SceneScaleController(float startingScale)
{
    restart(startingScale);
}

void SceneScaleController::restart(float startingScale)
{
    scale = std::clamp(startingScale, smallestSceneScale, 1.f);
    previousScale = scale;
    filled = 0;
    skipped = settlingFrames;
    windowsOver = 0;
    windowsUnder = 0;
    noDown = 0;
    noUp = 0;
    lastMove = Move::None;
    windowsSinceMove = 0;
}

bool SceneScaleController::add(double milliseconds)
{
    if (skipped > 0)
    {
        --skipped;
        return false;
    }

    window[(std::size_t) filled++] = milliseconds;

    if (filled < windowFrames)
        return false;

    filled = 0;
    auto middle = window.begin() + windowFrames / 2;
    std::nth_element(window.begin(), middle, window.end());
    return judge(*middle);
}

float SceneScaleController::nextUp() const
{
    return std::min(scale + step, 1.f);
}

bool SceneScaleController::judge(double median)
{
    noDown = std::max(noDown - 1, 0);
    noUp = std::max(noUp - 1, 0);
    ++windowsSinceMove;

    if (lastMove == Move::Down && windowsSinceMove == 1
        && median > beforeMove * (1.0 - leastSaving))
    {
        noDown = windowsWithoutDown;
        return moveTo(previousScale, Move::None, median);
    }

    auto growth = std::pow((double) nextUp() / scale, 2.0);
    windowsOver = median > over ? windowsOver + 1 : 0;
    windowsUnder = median * growth < predictedUnder ? windowsUnder + 1 : 0;

    if (windowsOver >= windowsToGoDown && noDown == 0 && scale > smallestSceneScale)
    {
        if (lastMove == Move::Up && windowsSinceMove <= windowsToProveUp)
            noUp = windowsWithoutUp;

        auto drop = median > farOver ? 2.f * step : step;
        return moveTo(
            std::max(scale - drop, smallestSceneScale), Move::Down, median);
    }

    if (windowsUnder >= windowsToGoUp && noUp == 0 && scale < 1.f)
        return moveTo(nextUp(), Move::Up, median);

    return false;
}

bool SceneScaleController::moveTo(float target, Move move, double median)
{
    previousScale = scale;
    scale = target;
    lastMove = move;
    beforeMove = median;
    windowsSinceMove = 0;
    windowsOver = 0;
    windowsUnder = 0;
    skipped = settlingFrames;
    return true;
}
} // namespace Litho::Render
