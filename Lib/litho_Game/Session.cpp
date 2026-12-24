#include "Session.h"

#include "Melody.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace Litho::Game
{
namespace
{
constexpr auto never = std::numeric_limits<double>::infinity();

Settings sanitised(Settings settings)
{
    settings.stoneCount = std::max(settings.stoneCount, 1);

    if (settings.phraseLengths.empty())
        settings.phraseLengths = {1};

    auto shortest = 1;

    for (auto& length: settings.phraseLengths)
    {
        length = std::max(length, shortest);
        shortest = length;
    }

    return settings;
}
} // namespace

Session::Session(Settings settingsToUse)
    : settings(sanitised(std::move(settingsToUse)))
{
    composeMelody();
}

void Session::start()
{
    if (currentPhase == Phase::Title)
        enter(Phase::Intro);
}

void Session::restart()
{
    ++restarts;
    composeMelody();
    currentRound = 0;
    matched = 0;
    enter(Phase::Intro);
    setDawnTarget(0.f);
}

void Session::stoneStruck(int stone)
{
    auto exists = stone >= 0 && stone < settings.stoneCount;

    if (!acceptsAnswers() || !exists)
        return;

    lastStrike = clock;

    if (stone != phrase()[(std::size_t) matched])
    {
        emit(EventKind::NoteWrong, stone, matched);
        emit(EventKind::Hush);
        matched = 0;
        enter(Phase::Wrong);
        return;
    }

    emit(EventKind::NoteCorrect, stone, matched);
    ++matched;

    if (matched == (int) phrase().size())
        completeRound();
}

void Session::update(double dt)
{
    delivered.clear();

    auto remaining = std::isfinite(dt) ? std::max(dt, 0.0) : 0.0;

    while (clock + remaining >= nextDeadline())
    {
        auto deadline = nextDeadline();
        remaining = std::max(remaining - (deadline - clock), 0.0);
        clock = deadline;
        reachDeadline();
    }

    clock += remaining;
    std::swap(delivered, pending);
}

std::span<const int> Session::phrase() const
{
    auto length = settings.phraseLengths[(std::size_t) currentRound];
    return std::span {melody}.first((std::size_t) length);
}

int Session::singingStone() const
{
    if (currentPhase != Phase::Calling || notesSung == 0)
        return -1;

    auto index = notesSung - 1;
    auto isHeld = clock < noteStart(index) + settings.noteHold;
    return isHeld ? phrase()[(std::size_t) index] : -1;
}

Prompt Session::prompt() const
{
    switch (currentPhase)
    {
        case Phase::Title:
            return Prompt::PressToStart;
        case Phase::Intro:
            return Prompt::None;
        case Phase::Calling:
            return Prompt::Listen;
        case Phase::Responding:
            return Prompt::YourTurn;
        case Phase::Wrong:
            return Prompt::TryAgain;
        case Phase::RoundComplete:
            return Prompt::RoundComplete;
        case Phase::Finale:
            return Prompt::Finale;
        case Phase::FreePlay:
            return Prompt::FreePlay;
    }

    return Prompt::None;
}

void Session::emit(EventKind kind, int stone, int index, float value)
{
    pending.push_back({kind, stone, index, currentRound, value, currentPhase});
}

void Session::enter(Phase next)
{
    currentPhase = next;
    clock = 0.0;
    lastStrike = 0.0;
    notesSung = 0;
    emit(EventKind::PhaseChanged);

    if (next == Phase::Calling)
        emit(EventKind::HeartCall);
    else if (next == Phase::Finale)
        emit(EventKind::FinaleBegan);
    else if (next == Phase::FreePlay)
        emit(EventKind::FreePlayBegan);
}

void Session::setDawnTarget(float target)
{
    dawn = target;
    emit(EventKind::DawnTargetChanged, -1, -1, target);
}

void Session::composeMelody()
{
    constexpr auto attempts = 16;
    auto previous = std::move(melody);
    auto runSeed = settings.seed ^ (restarts * 0xD6E8FEB86659FD93ull);

    for (auto attempt = 0; attempt < attempts; ++attempt)
    {
        auto seed = runSeed + (std::uint64_t) attempt * 0xA0761D6478BD642Full;
        melody =
            makeMelody(seed, settings.stoneCount, settings.phraseLengths.back());

        if (melody != previous)
            return;
    }
}

void Session::beginRound(int newRound)
{
    currentRound = newRound;
    matched = 0;
    enter(Phase::Calling);
}

void Session::completeRound()
{
    auto index = (std::size_t) currentRound;
    auto& targets = settings.dawnTargets;

    emit(EventKind::RoundComplete);
    setDawnTarget(index < targets.size() ? targets[index] : 1.f);
    enter(Phase::RoundComplete);
}

void Session::reachDeadline()
{
    switch (currentPhase)
    {
        case Phase::Intro:
        case Phase::Responding:
        case Phase::Wrong:
            beginRound(currentRound);
            break;

        case Phase::Calling:
            if (notesSung < (int) phrase().size())
            {
                auto index = notesSung++;
                emit(EventKind::SingNote, phrase()[(std::size_t) index], index);
            }
            else
            {
                enter(Phase::Responding);
            }
            break;

        case Phase::RoundComplete:
            if (currentRound + 1 < roundCount())
                beginRound(currentRound + 1);
            else
                enter(Phase::Finale);
            break;

        case Phase::Finale:
            enter(Phase::FreePlay);
            break;

        case Phase::Title:
        case Phase::FreePlay:
            break;
    }
}

double Session::nextDeadline() const
{
    switch (currentPhase)
    {
        case Phase::Intro:
            return settings.intro;

        case Phase::Calling:
            if (notesSung < (int) phrase().size())
                return noteStart(notesSung);

            return noteStart(notesSung - 1) + settings.callTail;

        case Phase::Responding:
            return settings.idleReplay > 0.0 ? lastStrike + settings.idleReplay
                                             : never;

        case Phase::Wrong:
            return settings.wrong;

        case Phase::RoundComplete:
            return settings.roundComplete;

        case Phase::Finale:
            return settings.finale;

        case Phase::Title:
        case Phase::FreePlay:
            return never;
    }

    return never;
}

double Session::noteStart(int index) const
{
    return settings.callLeadIn + index * settings.noteInterval;
}
} // namespace Litho::Game
