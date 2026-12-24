#include "GameView.h"

#include "Step.h"

#include <eacp/Core/Utils/Time.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace Litho
{
namespace
{
// A longer frame slows the game down instead of asking for ever more steps.
constexpr auto longestFrame = 0.1;

// Forgives the rounding in frames that are a whole number of steps long.
constexpr auto rounding = 1e-7;
} // namespace

GameView::GameView(App& appToShow)
    : app(appToShow)
{
    setSampleCount(1);
    setContinuous(true);

    // With two, a frame a hair longer than a refresh stalls the next one.
    setFramesInFlight(3);

    // Even at 60 rather than uneven above it, on a 120 Hz display.
    setMaxFps(60);

    // Fingers no longer come as mouse events.
    setHandlesTouchEvents();
}

void GameView::touchBegan(const eacp::Graphics::TouchEvent& event)
{
    onTouch(event);
}

void GameView::touchMoved(const eacp::Graphics::TouchEvent& event)
{
    onTouch(event);
}

void GameView::touchEnded(const eacp::Graphics::TouchEvent& event)
{
    onTouch(event);
}

void GameView::fitDrawable()
{
    auto displayScale = backingScale() / renderScale();
    auto pixels = getLocalBounds().h * displayScale;
    auto fitted = Render::drawableScale(pixels, tallestDrawable);

    if (std::abs(fitted - renderScale()) > 0.001f)
        setRenderScale(fitted);
}

void GameView::skipAhead(double seconds)
{
    auto steps = (int) std::lround(std::max(seconds, 0.0) * stepsPerSecond);

    for (auto index = 0; index < steps; ++index)
        step();
}

void GameView::update(eacp::Threads::FrameTime time)
{
    fitDrawable();

    auto taken = eacp::Time::Stopwatch {};
    auto seconds = std::clamp(time.delta, 0.0, longestFrame);
    undrawnSeconds += (float) seconds;
    collect(readControls((float) seconds));
    unspent += seconds;

    while (unspent + rounding >= stepSeconds)
    {
        step();
        unspent -= stepSeconds;
    }

    updateMilliseconds = taken.elapsedMilliseconds();
}

void GameView::collect(const Controls& controls)
{
    auto next = controls;
    next.look = next.look + waiting.look;
    next.jump = next.jump || waiting.jump;
    next.strike = next.strike || waiting.strike;
    next.start = next.start || waiting.start;
    next.restart = next.restart || waiting.restart;
    waiting = next;
}

void GameView::step()
{
    app.step(waiting);

    auto held = Controls {};
    held.move = waiting.move;
    held.usingGamepad = waiting.usingGamepad;
    held.usingTouch = waiting.usingTouch;
    held.touch = waiting.touch;
    held.safeInsets = waiting.safeInsets;
    waiting = held;
}

void GameView::render(eacp::GPU::Frame& frame)
{
    auto amount = saturate((float) (unspent / stepSeconds));
    auto taken = eacp::Time::Stopwatch {};
    app.render(frame, amount, std::exchange(undrawnSeconds, 0.f));

    if (!keepsTiming)
        return;

    timing.add(updateMilliseconds, taken.elapsedMilliseconds());
    timing.addSize(frame.pixelSize(), app.sceneScale());
}
} // namespace Litho
