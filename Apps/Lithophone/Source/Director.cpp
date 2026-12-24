#include "Director.h"

#include "Presentation.h"
#include "Sound.h"
#include "Step.h"

#include <litho_Core/Layout.h>

#include <eacp/Core/Utils/Console.h>
#include <eacp/Core/Utils/Format.h>

#include <algorithm>

namespace Litho
{
namespace
{
using Game::EventKind;
using Game::Phase;

constexpr auto dawnSeconds = 6.f;

const char* nameOf(Phase phase)
{
    switch (phase)
    {
        case Phase::Title:
            return "Title";
        case Phase::Intro:
            return "Intro";
        case Phase::Calling:
            return "Calling";
        case Phase::Responding:
            return "Responding";
        case Phase::Wrong:
            return "Wrong";
        case Phase::RoundComplete:
            return "RoundComplete";
        case Phase::Finale:
            return "Finale";
        case Phase::FreePlay:
            return "FreePlay";
    }

    return "";
}

Game::Settings settingsFor(const Options& options)
{
    auto settings = Game::Settings {};
    settings.seed = options.seed;
    settings.stoneCount = Layout::stoneCount;
    return settings;
}
} // namespace

Director::Director(const Options& options,
                   Sound& soundToUse,
                   Presentation& shownToUse)
    : sound(soundToUse)
    , shown(shownToUse)
    , session(settingsFor(options))
    , forcedDawn(options.dawn)
    , logs(options.log)
    , logsPlay(options.log && !options.autoplay)
{
    sound.setDawn(dawn());
    sound.setLayer(0);
}

void Director::jumpTo(Phase phase)
{
    constexpr auto longestJump = 600 * stepsPerSecond;

    if (session.phase() == phase)
        return;

    session.start();

    for (auto step = 0; step < longestJump && session.phase() != phase; ++step)
    {
        if (session.acceptsAnswers())
        {
            auto stone = session.phrase()[(std::size_t) session.progress()];
            auto errs = phase == Phase::Wrong ? 1 : 0;
            session.stoneStruck((stone + errs) % Layout::stoneCount);
        }

        session.update(stepSeconds);
    }

    currentDawn = dawnFrom = dawnTo = session.dawnTarget();
    dawnTime = dawnSeconds;
    sound.setDawn(dawn());
    enter(session.phase());

    auto hasWonRound = phase == Phase::RoundComplete || phase == Phase::Finale
                       || phase == Phase::FreePlay;
    sound.setLayer(session.round() + (hasWonRound ? 1 : 0));
}

void Director::step(const Controls& controls,
                    const PipState& pip,
                    const PlayerEvents& events)
{
    seconds += stepSeconds;

    if (controls.restart && session.phase() != Phase::Title)
    {
        session.restart();
        sound.restarted();
    }

    if (controls.start && session.phase() == Phase::Title)
    {
        session.start();
        sound.cue(Sound::Cue::Start);
    }

    relay(pip, events);
    session.update(stepSeconds);

    for (const auto& event: session.events())
        relay(event);

    easeDawn();
    logPlay(controls, pip);
}

void Director::relay(const PipState& pip, const PlayerEvents& events)
{
    jumps += events.jumped ? 1 : 0;
    swings += events.swingBegan ? 1 : 0;
    hits += events.strike ? 1 : 0;

    if (events.swingBegan)
        sound.malletSwung(pip.position);

    // The sound's scale is how fast he runs.
    for (const auto& footfall: events.footfalls)
        if (footfall.kind == Footfall::Kind::Step)
            sound.footstep(footfall.position,
                           footfall.surface,
                           footfall.intensity * Pip::runSpeed);

    if (events.jumped)
        sound.jumped(pip.position, pip.surface);

    if (events.landed)
        sound.landed(pip.position, pip.surface, *events.landed);

    if (events.wading)
        sound.waded(*events.wading);

    for (const auto& impact: events.impacts)
        sound.impact(impact);

    if (!events.strike)
        return;

    const auto& strike = *events.strike;
    shown.struck(strike);

    if (strike.stone >= 0)
    {
        sound.stoneStruck(strike.stone, strike.position, strike.strength);
        session.stoneStruck(strike.stone);
        logStrike(strike.stone);
    }
    else
        sound.groundStruck(strike.position, strike.surface, strike.strength);
}

void Director::relay(const Game::Event& event)
{
    switch (event.kind)
    {
        case EventKind::PhaseChanged:
            enter(event.phase);
            break;
        case EventKind::HeartCall:
            sound.heartCall();
            shown.heartCalled();
            break;
        case EventKind::SingNote:
            sound.stoneSung(event.stone);
            shown.sung(event.stone);
            break;
        case EventKind::NoteCorrect:
            sound.cue(Sound::Cue::NoteCorrect);
            break;
        case EventKind::NoteWrong:
            sound.cue(Sound::Cue::NoteWrong);
            break;
        case EventKind::Hush:
            sound.hush();
            shown.hushed();
            break;
        case EventKind::RoundComplete:
            sound.cue(Sound::Cue::RoundComplete);
            sound.roundComplete(event.round + 1);
            shown.roundCompleted(event.round);
            break;
        case EventKind::DawnTargetChanged:
            dawnFrom = currentDawn;
            dawnTo = event.value;
            dawnTime = 0.f;
            break;
        case EventKind::FinaleBegan:
            sound.cue(Sound::Cue::Finale);
            shown.finaleBegan();
            break;
        case EventKind::FreePlayBegan:
            sound.cue(Sound::Cue::FreePlay);
            break;
    }
}

void Director::enter(Phase phase)
{
    sound.setCalling(phase == Phase::Calling);

    if (phase == Phase::Responding)
        sound.cue(Sound::Cue::YourTurn);

    if (phase == Phase::Intro)
        sound.setLayer(0);

    if (!logs)
        return;

    eacp::Console::print(
        eacp::Strings::format(
            "{:8.2f} s  {:<13} round {}  dawn {:.2f}  swings {} hits {}{}",
            seconds,
            nameOf(phase),
            session.round() + 1,
            dawn(),
            swings,
            hits,
            strikesLogged));
    strikesLogged.clear();
}

void Director::logStrike(int stone)
{
    if (!logs)
        return;

    if (strikesLogged.empty())
        strikesLogged = "  after stones";

    strikesLogged += eacp::Strings::format(" {} ({:.2f})", stone, seconds);
}

// Twice a second.
void Director::logPlay(const Controls& controls, const PipState& pip)
{
    if (!logsPlay || session.phase() == Phase::Title || --stepsUntilPlayLogged > 0)
        return;

    stepsUntilPlayLogged = stepsPerSecond / 2;
    eacp::Console::print(eacp::Strings::format(
        "{:8.2f} s  pip {:.2f} {:.2f}  camera {:.2f}  jumps {} swings {}  {}",
        seconds,
        pip.position.x,
        pip.position.z,
        shown.cameraYaw(),
        jumps,
        swings,
        controls.usingTouch ? "touch" : "no touch"));
}

void Director::easeDawn()
{
    if (dawnTime >= dawnSeconds)
        return;

    dawnTime = std::min(dawnTime + stepDelta, dawnSeconds);
    currentDawn = lerp(dawnFrom, dawnTo, smoothstep(0.f, dawnSeconds, dawnTime));
    sound.setDawn(dawn());
}

Progress Director::progress() const
{
    auto phrase = session.phrase();

    auto result = Progress {};
    result.phase = session.phase();
    result.phaseTime = session.phaseTime();
    result.prompt = session.prompt();
    result.round = session.round();
    result.roundCount = session.roundCount();
    result.phrase.assign(phrase.begin(), phrase.end());
    result.answered = session.progress();
    result.singingStone = session.singingStone();

    for (const auto& event: session.events())
    {
        if (event.kind == EventKind::SingNote)
            result.noteSung = event.index;
        else if (event.kind == EventKind::NoteWrong)
            result.wrongNote = true;
    }

    return result;
}
} // namespace Litho
