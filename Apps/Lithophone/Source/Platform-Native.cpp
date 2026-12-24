#include "Platform.h"

namespace Litho::Platform
{
Options defaultOptions()
{
    return {};
}

Render::Quality deviceQuality()
{
    return Render::qualityForDevice(eacp::GPU::Device::shared().name());
}

void prepareWindow(eacp::Graphics::Window& window, const Options& options)
{
    // Without it Cmd+Q does nothing.
    auto menuBar = eacp::Graphics::MenuBar {};
    menuBar.add(eacp::Graphics::standardApplicationMenu("Lithophone"));
    eacp::Graphics::setApplicationMenuBar(menuBar, window);

    if (!options.windowed)
        window.setFullScreen(true);
}

bool quitsOnEscape()
{
    return true;
}
} // namespace Litho::Platform
