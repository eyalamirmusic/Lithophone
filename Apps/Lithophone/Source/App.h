#pragma once

#include "Autoplay.h"
#include "Director.h"
#include "Level.h"
#include "Options.h"
#include "Player.h"
#include "Presentation.h"
#include "Sound.h"

namespace Litho
{
// The game's parts, connected.
class App
{
public:
    explicit App(const Options& optionsToUse);

    // One simulation step.
    void step(const Controls& fromPlayer);

    void render(eacp::GPU::Frame& frame, float amount, float seconds);

    float sceneScale() { return presentation.gameRenderer().getSceneScale(); }

    bool isOnTitle() const { return now.progress.phase == Game::Phase::Title; }

    // Which on-screen controls work now.
    Touch::Mode touchMode() const;

private:
    void observe();

    Options options;
    Level level;
    Sound sound;
    Player player;
    Presentation presentation;
    Director director;
    Autoplay autoplay;

    // As of the last step.
    Snapshot now;
};
} // namespace Litho
