#include "MouseLock.h"

namespace Litho
{
MouseLock::MouseLock(eacp::Graphics::Window& windowToUse)
    : window(windowToUse)
{
}

void MouseLock::update(bool shouldLock, const Controls&, float)
{
    auto size = window.getSize();

    // Locking puts the pointer in the middle of the window. After a resize it may
    // be outside, where a click goes to another app.
    if (window.isMouseLocked() && (size.x != lockedSize.x || size.y != lockedSize.y))
        window.setMouseLocked(false);

    if (window.isMouseLocked() != shouldLock)
        window.setMouseLocked(shouldLock);

    lockedSize = size;
}
} // namespace Litho
