#include "GameWindow.h"

#include <EACPModelsRender/Capture/Still.h>

#include <cmath>

namespace Litho
{
namespace
{
constexpr auto title = "Lithophone";

eacp::Graphics::WindowOptions windowOptions(const Options& options)
{
    auto result = eacp::Graphics::WindowOptions {};
    result.title = title;
    result.backgroundColor = eacp::Graphics::Color {0.f, 0.f, 0.f};
    result.minWidth = 640;
    result.minHeight = 360;

    if (auto size = EACPModels::Render::withSize({}, options.windowSize))
    {
        result.width = size->width;
        result.height = size->height;
    }

    return result;
}
} // namespace

GameWindow::GameWindow(const Options& options)
    : isPlayedByBot(options.autoplay)
    , printsTiming(options.timing)
    , app(options)
    , view(app)
    , window(view, windowOptions(options))
    , controls(window, view)
{
    view.readControls = [this](float seconds) { return readControls(seconds); };
    view.keepsTiming = printsTiming;
    view.tallestDrawable = options.renderHeight.value_or(
        Render::defaultDrawableHeight(options.quality));

    // Without it Cmd+Q does nothing.
    auto menuBar = eacp::Graphics::MenuBar {};
    menuBar.add(eacp::Graphics::standardApplicationMenu(title));
    eacp::Graphics::setApplicationMenuBar(menuBar, window);

    if (!options.windowed)
        window.setFullScreen(true);

    // Not counted in frames: a hidden window draws none.
    if (options.quitAfter > 0.0)
        quitTimer.emplace(
            [] { eacp::Apps::quit(); },
            eacp::Time::MS {std::llround(options.quitAfter * 1000.0)});
}

GameWindow::~GameWindow()
{
    if (printsTiming)
        view.frameTiming().print();
}

Controls GameWindow::readControls(float seconds)
{
    auto result = controls.read(seconds);

    if (result.quit)
        eacp::Apps::quit();

    if (result.toggleFullscreen)
        window.setFullScreen(!window.isFullScreen());

    // A bot has no use for the mouse, and its owner may.
    lockMouse(!app.isOnTitle() && !isPlayedByBot);
    return result;
}

void GameWindow::lockMouse(bool shouldLock)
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
