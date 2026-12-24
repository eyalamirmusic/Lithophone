#pragma once

#include "GameState.h"
#include "Options.h"
#include "SoundLog.h"
#include "SoundRecording.h"

#include <litho_Audio/Engine.h>
#include <litho_Core/Layout.h>
#include <litho_Music/Score.h>

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace Litho
{
// Everything the game asks to hear. Called on the main thread, from inside the
// simulation's steps.
//
// A window plays on the default device. A capture has none: each step renders its own
// share of the sound instead, so the levels are live and the same every time.
class Sound
{
public:
    enum class Cue
    {
        Start,
        YourTurn,
        NoteCorrect,
        NoteWrong,
        RoundComplete,
        Finale,
        FreePlay
    };

    explicit Sound(const Options& options);
    ~Sound();

    Sound(const Sound&) = delete;
    Sound& operator=(const Sound&) = delete;

    // Once a frame: follows the output device when it changes.
    void update();

    // Once a step, after everything else.
    void step(float dt);

    SoundLevels levels() const;

    void stoneStruck(int stone, const Vec3& position, float strength);
    void groundStruck(const Vec3& position, Surface surface, float strength);
    void stoneSung(int stone);
    void heartCall();

    // Damps every ringing stone.
    void hush();

    void malletSwung(const Vec3& position);
    void footstep(const Vec3& position, Surface surface, float speed);
    void jumped(const Vec3& position, Surface surface);
    void landed(const Vec3& position, Surface surface, float speed);
    void waded(const Wading& wading);

    // Of all that a moment brings, only the loudest few are played.
    void impact(const Impact& impact);

    void cue(Cue cue);

    // Rounds won so far, from 1. The music rises into its next layer.
    void roundComplete(int round);
    void restarted();

    // Each only when it changes.
    void setDawn(float dawn);
    void setLayer(int completedRounds);
    void setCalling(bool isCalling);

    void setListener(const Vec3& position, const Vec3& forward);

private:
    class ScoreSource final : public Audio::Source
    {
    public:
        explicit ScoreSource(Music::Score& scoreToPlay);

        void prepare(double sampleRate, int maxBlockSize) override;
        void render(float* left, float* right, int numSamples) noexcept override;

        // Preparing clears the score, so its state has to be given again.
        bool takeCleared();

        // Offline only: keeps what the score plays by itself.
        SoundRecording* copy = nullptr;

    private:
        Music::Score& score;
        bool wasCleared = false;
    };

    // A chime of a small tune, waiting for its moment.
    struct Chime
    {
        float seconds = 0.f;
        float size = 0.f;
        float impulse = 0.f;
        Vec3 position;
    };

    void playChimes(float dt);
    void playImpacts(float dt);
    void playRock(const Impact& impact);
    void playChimeKnock(const Impact& impact);
    void renderStep(float dt);
    void writeRecording() const;
    Vec3 inFrontOfListener() const;

    void note(std::string_view kind,
              std::string_view detail,
              float amount,
              const Vec3& position);

    // Destroyed last to first: the engine's stream stops before the score goes.
    Music::Score score;
    ScoreSource source {score};
    Audio::Engine engine;
    Audio::Listener listener;
    std::vector<Chime> chimes;

    // Of the step under way.
    std::vector<Impact> impacts;

    // How many rocks may still sound; it fills up again with time.
    float rockAllowance = 0.f;
    std::array<float, Layout::chimeCount> chimeRests {};

    int layers = 0;
    float dawn = 0.f;
    bool calling = false;

    // Without a device the steps render the sound, heard or not: the stones' light
    // goes by it.
    bool isOffline = false;
    std::string wavPath;
    SoundRecording recording;
    SoundRecording scoreRecording;
    SoundLog log;
    double unrendered = 0.0;
    std::vector<float> left;
    std::vector<float> right;
};
} // namespace Litho
