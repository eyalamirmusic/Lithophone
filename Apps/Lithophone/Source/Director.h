#pragma once

#include "GameState.h"
#include "Options.h"

namespace Litho
{
class Presentation;
class Sound;

// Runs the call and response and tells sight and sound what happens.
class Director
{
public:
    Director(const Options& options, Sound& soundToUse, Presentation& shownToUse);

    // Plays through to the first time the session is in this phase, unseen.
    void jumpTo(Game::Phase phase);

    void step(const Controls& controls,
              const PipState& pip,
              const PlayerEvents& events);

    Progress progress() const;
    float dawn() const { return forcedDawn.value_or(currentDawn); }

private:
    void relay(const PipState& pip, const PlayerEvents& events);
    void relay(const Game::Event& event);
    void enter(Game::Phase phase);
    void logStrike(int stone);
    void logPlay(const Controls& controls, const PipState& pip);
    void easeDawn();

    Sound& sound;
    Presentation& shown;
    Game::Session session;
    std::optional<float> forcedDawn;
    bool logs = false;

    // Not for the bot, whose log is the phases alone.
    bool logsPlay = false;
    int stepsUntilPlayLogged = 0;

    // Since the last line printed.
    std::string strikesLogged;

    // Since the start.
    int jumps = 0;
    int swings = 0;
    int hits = 0;

    double seconds = 0.0;
    float currentDawn = 0.f;
    float dawnFrom = 0.f;
    float dawnTo = 0.f;
    float dawnTime = 0.f;
};
} // namespace Litho
