#pragma once

#include "GameState.h"

#include <eacp/Graphics/Input/GameInput.h>

namespace Litho
{
// Keyboard, mouse and every connected gamepad as Controls.
class ControlsReader
{
public:
    // Both must outlive it. Only clicks in the view start the game.
    ControlsReader(eacp::Graphics::Window& window,
                   const eacp::Graphics::View& viewToUse);

    // Once a frame.
    Controls read(float dt);

private:
    eacp::Graphics::GameInput input;
    const eacp::Graphics::View& view;
    bool usingGamepad = false;

    // By gamepad, so that a held trigger strikes once.
    std::vector<int> heldTriggers;
};
} // namespace Litho
