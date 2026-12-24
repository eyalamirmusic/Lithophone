#include "HudDirector.h"

#include <litho_Core/Layout.h>

namespace Litho
{
namespace
{
using Game::Phase;

constexpr auto hintsShownFor = 8.f;
HUD::Screen screenFor(const Snapshot& now, const Ending& ending)
{
    if (now.progress.phase == Phase::Title)
        return HUD::Screen::Title;

    return ending.isShown(now) ? HUD::Screen::End : HUD::Screen::Playing;
}

HUD::Prompt promptFor(Game::Prompt prompt)
{
    switch (prompt)
    {
        case Game::Prompt::None:
            return HUD::Prompt::None;
        case Game::Prompt::PressToStart:
            return HUD::Prompt::PressToStart;
        case Game::Prompt::Listen:
            return HUD::Prompt::Listen;
        case Game::Prompt::YourTurn:
            return HUD::Prompt::YourTurn;
        case Game::Prompt::TryAgain:
            return HUD::Prompt::TryAgain;
        case Game::Prompt::RoundComplete:
            return HUD::Prompt::RoundComplete;
        case Game::Prompt::Finale:
            return HUD::Prompt::Finale;
        case Game::Prompt::FreePlay:
            return HUD::Prompt::FreePlay;
    }

    return HUD::Prompt::None;
}

bool isCinematic(Phase phase)
{
    return phase == Phase::Intro || phase == Phase::Finale;
}

bool isFirstAnswer(const Progress& progress)
{
    return progress.phase == Phase::Responding && progress.round == 0;
}

HUD::TouchButton touchButton(const Touch::ButtonVisual& button)
{
    return {.centre = {button.center.x, button.center.y},
            .radius = button.radius,
            .held = button.held,
            .visible = button.visible};
}

HUD::TouchControls touchControls(const Touch::Visuals& visuals)
{
    const auto& stick = visuals.stick;

    return {.stick = {.centre = {stick.base.x, stick.base.y},
                      .knob = {stick.knob.x, stick.knob.y},
                      .radius = stick.visible ? stick.radius : 0.f,
                      .active = stick.active},
            .jump = touchButton(visuals.jump),
            .strike = touchButton(visuals.strike),
            .restart = touchButton(visuals.restart)};
}
} // namespace

void HudDirector::step(const Snapshot& now, float dt)
{
    if (!visible)
        return;

    if (overlay == nullptr)
        overlay = std::make_unique<HUD::Overlay>();

    clock += dt;
    ending.step(now);
    follow(now.progress, dt);
    overlay->update(stateFor(now), dt);
}

void HudDirector::draw(eacp::GPU::Frame& frame)
{
    if (visible && overlay != nullptr)
        overlay->draw(frame, frame.logicalSize(), frame.backingScale());
}

void HudDirector::follow(const Progress& progress, float dt)
{
    if (progress.noteSung)
        sungIndex = *progress.noteSung;

    if (progress.phase == Phase::Intro)
        hintSeconds = 0.f;
    else if (isFirstAnswer(progress))
        hintSeconds += dt;
}

HUD::State HudDirector::stateFor(const Snapshot& now) const
{
    const auto& progress = now.progress;

    auto state = HUD::State {};
    state.screen = screenFor(now, ending);
    state.prompt = promptFor(progress.prompt);
    state.phraseLength = (int) progress.phrase.size();
    state.progress = progress.answered;
    state.singingIndex = progress.singingStone >= 0 ? sungIndex : -1;

    for (auto stone: progress.phrase)
        state.noteColours.push_back(stoneOrHeart(stone).glyphColour);

    state.round = progress.round;
    state.wrongPulse = progress.wrongNote;
    state.letterbox = isCinematic(progress.phase) ? 1.f : 0.f;
    state.daylight = now.dawn;
    state.usingGamepad = now.usingGamepad;
    state.usingTouch = now.usingTouch;
    state.touch = touchControls(now.touch);
    state.safeInsets = now.safeInsets;
    state.showControls = isFirstAnswer(progress) && hintSeconds < hintsShownFor;
    state.time = clock;
    return state;
}
} // namespace Litho
