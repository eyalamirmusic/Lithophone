#include "GameWindow.h"

#include "Platform.h"

#include <EACPModelsRender/Capture/Still.h>

#include <cmath>

namespace Litho
{
namespace
{
eacp::Graphics::WindowOptions windowOptions(const Options& options)
{
    auto result = eacp::Graphics::WindowOptions {};
    result.title = "Lithophone";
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
    , mouseLock(window)
{
    view.readControls = [this](float seconds) { return readControls(seconds); };
    view.onTouch = [this](const auto& event) { touch.handle(event); };

    // Not in a browser: there eacp cancels each finger itself.
    window.events.onActivationChanged = [this](bool isActive)
    {
        if (!isActive)
            touch.cancelAll();
    };

    view.keepsTiming = printsTiming;
    view.tallestDrawable = options.renderHeight.value_or(
        Render::defaultDrawableHeight(options.quality));

    Platform::prepareWindow(window, options);

    if (options.log)
        eacp::Console::print("GPU device: " + eacp::GPU::Device::shared().name());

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

    if (result.quit && Platform::quitsOnEscape())
        eacp::Apps::quit();

    if (result.toggleFullscreen)
        window.setFullScreen(!window.isFullScreen());

    // Before the fingers' presses go in: only a key or a click may ask for the
    // lock.
    auto pressed = result;
    touch.addTo(result, view, app.touchMode());

    // A bot has no use for the mouse, and its owner may.
    auto usesMouse = !isPlayedByBot && !result.usingTouch;
    mouseLock.update(!app.isOnTitle() && usesMouse, pressed, seconds);
    return result;
}
} // namespace Litho
