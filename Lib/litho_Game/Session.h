#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace Litho::Game
{
enum class Phase
{
    Title,
    Intro,
    Calling,
    Responding,
    Wrong,
    RoundComplete,
    Finale,
    FreePlay
};

enum class Prompt
{
    None,
    PressToStart,
    Listen,
    YourTurn,
    TryAgain,
    RoundComplete,
    Finale,
    FreePlay
};

enum class EventKind
{
    PhaseChanged,
    HeartCall,
    SingNote,
    NoteCorrect,
    NoteWrong,
    Hush,
    RoundComplete,
    DawnTargetChanged,
    FinaleBegan,
    FreePlayBegan
};

struct Event
{
    bool operator==(const Event&) const = default;

    EventKind kind = EventKind::PhaseChanged;

    // The stone sung or struck, or -1.
    int stone = -1;

    // Position in the phrase for SingNote, NoteCorrect and NoteWrong, or -1.
    int index = -1;

    // Zero-based.
    int round = 0;

    // The new target for DawnTargetChanged.
    float value = 0.f;

    // The phase the session was in, or the one entered for PhaseChanged.
    Phase phase = Phase::Title;
};

// Durations are in seconds.
struct Settings
{
    std::uint64_t seed = 1;
    int stoneCount = 5;

    // One per round. Each phrase extends the one before, so lengths never shrink.
    std::vector<int> phraseLengths {3, 4, 5};

    // One per completed round; any missing entry is 1.
    std::vector<float> dawnTargets {0.33f, 0.66f, 1.f};

    double intro = 6.0;
    double callLeadIn = 1.2;
    double noteInterval = 0.85;

    // How long singingStone() holds each note.
    double noteHold = 0.68;

    // From the start of the last sung note to Responding.
    double callTail = 0.7;

    // Zero or less never replays.
    double idleReplay = 14.0;
    double wrong = 1.8;
    double roundComplete = 5.0;
    double finale = 14.0;
};

class Session
{
public:
    explicit Session(Settings settingsToUse = {});

    // Only does something on the title screen.
    void start();
    void restart();
    void stoneStruck(int stone);
    void update(double dt);

    // Everything produced since the previous update() returned, including by the calls
    // above, as of the latest update(). Read it once after each update().
    const std::vector<Event>& events() const { return delivered; }

    Phase phase() const { return currentPhase; }
    float phaseTime() const { return (float) clock; }

    // Zero-based; stays on the last round through the finale and free play.
    int round() const { return currentRound; }
    int roundCount() const { return (int) settings.phraseLengths.size(); }

    // Valid until the next non-const call.
    std::span<const int> phrase() const;
    int progress() const { return matched; }
    int singingStone() const;
    float dawnTarget() const { return dawn; }
    Prompt prompt() const;
    bool acceptsAnswers() const { return currentPhase == Phase::Responding; }

    const Settings& getSettings() const { return settings; }

private:
    void emit(EventKind kind, int stone = -1, int index = -1, float value = 0.f);
    void enter(Phase next);
    void setDawnTarget(float target);
    void composeMelody();
    void beginRound(int newRound);
    void completeRound();
    void reachDeadline();
    double nextDeadline() const;
    double noteStart(int index) const;

    Settings settings;
    std::vector<int> melody;
    std::vector<Event> pending;
    std::vector<Event> delivered;
    Phase currentPhase = Phase::Title;
    double clock = 0.0;
    double lastStrike = 0.0;
    float dawn = 0.f;
    int currentRound = 0;
    int matched = 0;
    int notesSung = 0;
    std::uint64_t restarts = 0;
};
} // namespace Litho::Game
