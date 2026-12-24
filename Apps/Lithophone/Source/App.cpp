#include "App.h"

#include "Step.h"

namespace Litho
{
App::App(const Options& optionsToUse)
    : options(optionsToUse)
    , level(options.quality, options.plants)
    , sound(options)
    , player(level.physics(), options.physicsReport)
    , presentation(level, options.quality)
    , director(options, sound, presentation)
    , autoplay(level.physics().bosses, options.visit)
{
    if (options.phase)
        director.jumpTo(*options.phase);

    if (options.detours)
        autoplay.takeDetours();

    presentation.showHud(!options.noHud);

    // Pictures are the same whatever else the machine is doing.
    presentation.gameRenderer().setSceneScale(options.renderScale);
    presentation.gameRenderer().setDynamicResolution(options.out.empty()
                                                     && !options.noDynamicResolution);

    if (!options.noEffects)
        presentation.addEffects();

    if (options.portrait)
        presentation.holdPortrait(radians(*options.portrait));

    if (options.dawnSweep > 0.f)
    {
        options.dawn = 0.f;
        presentation.logLook();
    }

    observe();
    presentation.reset(now);
}

Touch::Mode App::touchMode() const
{
    if (isOnTitle())
        return Touch::Mode::Title;

    // For as long as play is free, not just under the end card: fingers have no
    // other way to restart.
    return now.progress.phase == Game::Phase::FreePlay ? Touch::Mode::Ended
                                                       : Touch::Mode::Playing;
}

void App::step(const Controls& fromPlayer)
{
    auto controls = fromPlayer;

    if (options.autoplay)
    {
        controls = autoplay.step(now, presentation.cameraYaw(), stepDelta);
        controls.restart = fromPlayer.restart;

        // The camera finds its own way behind the bot.
        controls.look = {};
    }

    auto wasOnTitle = isOnTitle();
    auto restarts = controls.restart && !wasOnTitle;

    if (restarts)
        player.reset();
    else
        player.act(now.progress, presentation.cameraYaw());

    player.step(wasOnTitle || restarts ? Controls {} : controls,
                presentation.cameraYaw(),
                stepDelta);
    director.step(controls, player.pip(), player.events());
    now.usingGamepad = controls.usingGamepad;
    now.usingTouch = fromPlayer.usingTouch;
    now.touch = fromPlayer.touch;
    now.safeInsets = fromPlayer.safeInsets;

    if (options.dawnSweep > 0.f)
        options.dawn = saturate(*options.dawn + stepDelta / options.dawnSweep);

    observe();

    if (restarts)
        presentation.reset(now);

    presentation.step(now, wasOnTitle ? Vec2 {} : controls.look, stepDelta);
    sound.setListener(presentation.cameraEye(), presentation.cameraForward());
    sound.step(stepDelta);
}

void App::render(eacp::GPU::Frame& frame, float amount, float seconds)
{
    sound.update();
    presentation.render(frame, amount, seconds);
}

void App::observe()
{
    now.pip = player.pip();
    now.events = player.events();
    now.rocks = player.rocks();
    now.chimes = player.chimes();
    now.progress = director.progress();
    now.dawn = options.dawnSweep > 0.f ? *options.dawn : director.dawn();
    now.sound = sound.levels();
}
} // namespace Litho
