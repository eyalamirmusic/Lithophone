#pragma once

#include "Ending.h"
#include "GameState.h"

#include <litho_HUD/Overlay.h>

#include <memory>

namespace Litho
{
// Tells the overlay what the session is doing, and draws it.
class HudDirector
{
public:
    void setVisible(bool shouldBeVisible) { visible = shouldBeVisible; }

    // Once a simulation step, so that skipped time animates the overlay too.
    void step(const Snapshot& now, float dt);

    // Over the finished picture, with no pass open.
    void draw(eacp::GPU::Frame& frame);

private:
    HUD::State stateFor(const Snapshot& now) const;
    void follow(const Progress& progress, float dt);

    // Made by the first step, when the GPU device is up.
    std::unique_ptr<HUD::Overlay> overlay;

    Ending ending;
    bool visible = true;
    float clock = 0.f;

    // The latest note sung, by its place in the phrase.
    int sungIndex = -1;

    // How long the control hints have been up in this game.
    float hintSeconds = 0.f;
};
} // namespace Litho
