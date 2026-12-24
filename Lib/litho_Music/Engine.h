#pragma once

#include <litho_Music/Ambience.h>
#include <litho_Music/Birds.h>
#include <litho_Music/Commands.h>
#include <litho_Music/Plucks.h>
#include <litho_Music/Space.h>
#include <litho_Music/Sustained.h>

namespace Litho::Music
{
// The audio-thread side of Score: composes on a sixteenth-note grid and mixes.
struct Engine
{
    explicit Engine(std::uint32_t seedToUse);

    void prepare(double newSampleRate);
    void render(float* left, float* right, int numSamples) noexcept;

    CommandQueue commands;
    std::atomic<float> dawnTarget {0.f};
    std::atomic<bool> callingTarget {false};
    std::atomic<std::int64_t> samplesPlayed {0};
    std::atomic<double> arrival {0.0};
    double samplesPerBeat = 48000.0 * 0.85;

    // Game thread only: what the score was last asked for.
    int requestedLayers = 0;

private:
    struct ScheduledNote
    {
        bool waiting = false;
        bool bell = false;
        double beat = 0.0;
        int degree = 0;
        float velocity = 1.f;
        float pan = 0.f;
        float seconds = 3.f;
        float brightness = 0.5f;
    };

    struct ArpeggioStep
    {
        int degree = 10;
        float weight = 1.f;
    };

    void startOver();
    void renderBlock();

    void handleCommands();
    void answer(int stone);
    void beginRise(int newLayers, float strength);
    void updateControls();

    void advanceSequencer();
    void playSixteenth(std::int64_t step);
    void playBar(std::int64_t bar);
    void playArrival();
    void playChord(int index);
    void playArpeggio(int eighth);
    void playStar();
    void composeArpeggio();
    void varyArpeggio();

    void schedule(const ScheduledNote& note);
    void playDueNotes();

    void mixDown();
    double currentBeat() const;

    std::uint32_t seed;
    Rng rng;
    Timing timing;

    std::int64_t position = 0;
    std::int64_t nextSixteenth = 0;
    int available = 0;

    float fade = 0.f;
    bool restarting = false;

    int layers = 0;
    int wantedLayers = 0;
    bool arrivalPending = false;
    double pendingArrivalBeat = 0.0;
    float arrivalStrength = 0.f;

    Controls controls;
    float dip = 0.f;
    float dipHold = 0.f;

    // Seconds since the sunrise arrived, or -1, and how far it has calmed down.
    float sinceSunrise = -1.f;
    float settled = 0.f;

    int chordInPhrase = 0;
    int progression = 0;
    int chordIndex = 0;
    int barsInChord = 0;
    std::array<ArpeggioStep, 8> arpeggio;
    std::array<ScheduledNote, 64> scheduled;

    Drone drone;
    Lean lean;
    Pad pad;
    Bass bass;
    Shimmer shimmer;
    Swell swell;
    VoicePool<PluckVoice, 20> plucks;
    VoicePool<BellVoice, 24> bells;
    PluckBody pluckBody;
    Wind wind;
    Water water;
    Crickets crickets;
    Birds birds;
    Echo echo;
    Reverb reverb;

    StereoBlock melody;
    StereoBlock bellBus;
    StereoBlock padBus;
    StereoBlock lowBus;
    StereoBlock swellBus;
    StereoBlock airBus;
    StereoBlock creatureBus;
    StereoBlock send;
    StereoBlock output;

    Ramp melodyGain;
    Ramp padGain;
    Ramp masterGain;
    Ramp dipMix;
    std::array<Svf, 2> dipFilters;
};
} // namespace Litho::Music
