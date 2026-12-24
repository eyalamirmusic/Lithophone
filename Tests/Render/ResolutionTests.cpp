#include <litho_Render/GameRenderer.h>
#include <litho_Render/Resolution.h>

#include <litho_Core/Terrain.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <functional>

using namespace nano;
using namespace Litho;
using namespace Litho::Render;

namespace
{
struct Run
{
    int changes = 0;
    float least = 1.f;
    float greatest = 0.f;
};

// A minute of frames that cost what the scale makes them.
Run play(SceneScaleController& controller,
         const std::function<double(float scale)>& cost,
         int frames = 3600)
{
    auto run = Run {};

    for (auto frame = 0; frame < frames; ++frame)
    {
        run.changes += controller.add(cost(controller.getScale())) ? 1 : 0;
        run.least = std::min(run.least, controller.getScale());
        run.greatest = std::max(run.greatest, controller.getScale());
    }

    return run;
}

double byPixels(double fixed, double shaded, float scale)
{
    return fixed + shaded * scale * scale;
}
} // namespace

auto tHoldsBudget = test("Render/scaleFallsUntilTheBudgetHolds") = []
{
    auto controller = SceneScaleController {1.f};
    auto cost = [](float scale) { return byPixels(3.0, 14.0, scale); };
    auto run = play(controller, cost);

    check(cost(controller.getScale()) < 13.5);
    check(controller.getScale() >= 0.7f);
    check(run.changes <= 3);
    check(play(controller, cost).changes == 0);
};

auto tClimbsBack = test("Render/scaleClimbsWhenThereIsRoom") = []
{
    auto controller = SceneScaleController {0.6f};
    play(controller, [](float scale) { return byPixels(2.0, 5.0, scale); });
    check(controller.getScale() == 1.f);
};

auto tBandIsQuiet = test("Render/scaleStaysInsideTheBand") = []
{
    auto controller = SceneScaleController {0.8f};
    auto run = play(controller, [](float) { return 12.0; });
    check(run.changes == 0);
};

auto tSpikesAreIgnored = test("Render/scaleIgnoresShortSpikes") = []
{
    auto controller = SceneScaleController {0.8f};
    auto frame = 0;
    auto run = play(controller,
                    [&](float) { return ++frame % 20 < 4 ? 28.0 : 11.0; });
    check(run.changes == 0);
};

// As on a processor that slows its clock when it has little to do.
auto tUselessSteps = test("Render/scaleComesBackWhenFewerPixelsDoNotHelp") = []
{
    auto controller = SceneScaleController {0.8f};
    auto run = play(controller, [](float) { return 14.5; });
    check(run.least >= 0.69f);
    check(run.changes <= 6);

    auto timesBelow = 0;

    for (auto index = 0; index < 3600; ++index)
    {
        controller.add(14.5);
        timesBelow += controller.getScale() < 0.79f ? 1 : 0;
    }

    check(timesBelow < 600);
};

auto tDevices = test("Render/qualityFollowsTheDevice") = []
{
    check(qualityForDevice("Apple M1") == Quality::Low);
    check(qualityForDevice("Apple M2 Pro") == Quality::Low);
    check(qualityForDevice("Apple M1 Max") == Quality::Medium);
    check(qualityForDevice("Apple M3") == Quality::Medium);
    check(qualityForDevice("Apple M4 Max") == Quality::High);
    check(qualityForDevice("Apple M10 Pro") == Quality::High);
    check(qualityForDevice("Something else") == Quality::High);
};

auto tDrawable = test("Render/drawableIsNoTallerThanAsked") = []
{
    check(drawableScale(1440.f, 1440) == 1.f);
    check(drawableScale(2880.f, 1440) == 0.5f);
    check(drawableScale(2880.f, 0) == 1.f);
    check(std::abs(drawableScale(2234.f, 1440) * 2234.f - 1440.f) < 0.5f);
};

auto tSceneScale = test("Render/smallDrawablesAreDrawnInFull") = []
{
    check(startingSceneScale(Quality::High, 900) == 1.f);
    check(std::abs(startingSceneScale(Quality::High, 1440) - 0.75f) < 1e-4f);
    check(startingSceneScale(Quality::Low, 4000) == smallestSceneScale);
};

auto tWeb = test("Render/aBrowserDrawsFewerPixelsAndTracesNoRays") = []
{
    auto height = defaultDrawableHeight(Quality::Web);
    check(startingSceneScale(Quality::Web, height)
          < startingSceneScale(Quality::Low, height));
    check(!tracesReflections(Quality::Web));
    check(!tracesReflections(Quality::Low));
    check(tracesReflections(Quality::Medium));
    check(tracesReflections(Quality::High));
};

// Else the water ends in a straight line in front of its shore.
auto tPoolReach = test("Render/poolEndsBehindItsShore") = []
{
    for (auto along = -1.f; along <= 1.f; along += 0.005f)
    {
        auto offset = along * poolWaterReach;
        check(groundHeight(poolWaterReach, offset) > Layout::waterLevel);
        check(groundHeight(-poolWaterReach, offset) > Layout::waterLevel);
        check(groundHeight(offset, poolWaterReach) > Layout::waterLevel);
        check(groundHeight(offset, -poolWaterReach) > Layout::waterLevel);
    }
};
