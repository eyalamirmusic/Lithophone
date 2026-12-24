#pragma once

#include "App.h"
#include "EffectsDirectorTiming.h"

#include <eacp/GPU/GPU.h>

#include <functional>

namespace Litho
{
// Turns real time into the simulation's fixed steps and draws in between them.
class GameView final : public eacp::GPU::GPUView
{
public:
    explicit GameView(App& appToShow);

    // Simulates without drawing.
    void skipAhead(double seconds);

    void update(eacp::Threads::FrameTime time) override;
    void render(eacp::GPU::Frame& frame) override;

    const FrameTiming& frameTiming() const { return timing; }

    // The GameInput reads the keys; taking them here keeps the system from
    // answering each with a beep.
    void keyDown(const eacp::Graphics::KeyEvent&) override {}

    void touchBegan(const eacp::Graphics::TouchEvent& event) override;
    void touchMoved(const eacp::Graphics::TouchEvent& event) override;
    void touchEnded(const eacp::Graphics::TouchEvent& event) override;

    // Once a frame, before its steps.
    std::function<Controls(float seconds)> readControls = [](float)
    { return Controls {}; };

    // Every phase of every finger.
    std::function<void(const eacp::Graphics::TouchEvent&)> onTouch =
        [](const auto&) {};

    // It grows with every frame, so only where it will be printed.
    bool keepsTiming = false;

    // In pixels; the display stretches it over a taller view. 0 is no limit.
    int tallestDrawable = 0;

private:
    void fitDrawable();
    void collect(const Controls& controls);
    void step();

    App& app;

    // Presses and turns add up here until a step takes them.
    Controls waiting;
    double unspent = 0.0;

    // An update may go undrawn, and a resize draws without an update.
    float undrawnSeconds = 0.f;

    FrameTiming timing;
    double updateMilliseconds = 0.0;
};
} // namespace Litho
