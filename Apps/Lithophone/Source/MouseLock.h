#pragma once

#include "GameState.h"

#include <eacp/Graphics/Graphics.h>

namespace Litho
{
// Keeps the pointer in the window while the game is played. CMake builds one of
// MouseLock-Native.cpp and MouseLock-Web.cpp.
class MouseLock
{
public:
    // The window must outlive it.
    explicit MouseLock(eacp::Graphics::Window& windowToUse);

    // Once a frame, with that frame's controls.
    void update(bool shouldLock, const Controls& controls, float seconds);

private:
    eacp::Graphics::Window& window;

    // Native: the window's when the lock was last looked at.
    [[maybe_unused]] eacp::Graphics::Point lockedSize;

    // Web: since the last click or key press that has not asked for a lock yet.
    [[maybe_unused]] float secondsSincePress = 1000.f;
};
} // namespace Litho
