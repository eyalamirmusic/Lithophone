#pragma once

#include "Controls.h"
#include "GameView.h"
#include "MouseLock.h"
#include "TouchReader.h"

#include <eacp/Core/Threads/Timer.h>
#include <eacp/Graphics/Graphics.h>

#include <optional>

namespace Litho
{
// The game in a window, played by a person.
class GameWindow
{
public:
    explicit GameWindow(const Options& options);
    ~GameWindow();

private:
    Controls readControls(float seconds);

    bool isPlayedByBot = false;
    bool printsTiming = false;

    // Destroyed last to first: the input before the window it listens to, the
    // window before the view it shows.
    App app;
    TouchReader touch;
    GameView view;
    eacp::Graphics::Window window;
    ControlsReader controls;
    MouseLock mouseLock;

    std::optional<eacp::Threads::Timer> quitTimer;
};
} // namespace Litho
