#include "Platform.h"

namespace Litho::Platform
{
Options defaultOptions()
{
    auto options = Options {};
    options.windowed = true;

    // It goes by the GPU's times, which a browser does not tell.
    options.noDynamicResolution = true;
    return options;
}

Render::Quality deviceQuality()
{
    return Render::Quality::Web;
}

// The page's own layout is the window's, and full screen takes a key press.
void prepareWindow(eacp::Graphics::Window&, const Options&) {}

// Escape gives the pointer back, which is the browser's doing.
bool quitsOnEscape()
{
    return false;
}
} // namespace Litho::Platform
