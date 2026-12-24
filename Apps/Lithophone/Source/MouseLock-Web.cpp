#include "MouseLock.h"

namespace Litho
{
namespace
{
// A browser grants the lock only this soon after a click or key press. The press
// that starts the game comes a frame before the game asks for the lock.
constexpr auto longestWait = 1.f;
} // namespace

MouseLock::MouseLock(eacp::Graphics::Window& windowToUse)
    : window(windowToUse)
{
}

// Escape ends the lock without the window knowing, so isMouseLocked() is only
// what was last asked for, and every press asks again.
void MouseLock::update(bool shouldLock, const Controls& controls, float seconds)
{
    secondsSincePress = controls.start ? 0.f : secondsSincePress + seconds;

    if (!shouldLock)
    {
        if (window.isMouseLocked())
            window.setMouseLocked(false);

        return;
    }

    if (secondsSincePress > longestWait)
        return;

    window.setMouseLocked(true);
    secondsSincePress = 2.f * longestWait;
}
} // namespace Litho
