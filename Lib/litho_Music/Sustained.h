#pragma once

#include <litho_Music/Dsp.h>
#include <litho_Music/Harmony.h>

namespace Litho::Music
{
// Layer 0: detuned saws on D and A under a slowly breathing lowpass.
class Drone
{
public:
    void prepare(const Timing& newTiming) { timing = newTiming; }
    void reset();
    void render(const Controls& controls, StereoBlock& out);

private:
    static constexpr auto oscillatorCount = std::size_t {8};

    Timing timing;
    std::array<float, oscillatorCount> phases {};
    std::array<Ramp, oscillatorCount> gains;
    std::array<Svf, 4> filters;
    Ramp level;
    double seconds = 0.0;
};

// The struck stones, held softly: each fades in after a strike and melts away.
class Lean
{
public:
    void prepare(const Timing& newTiming) { timing = newTiming; }
    void reset();
    void strike(int stone);
    void render(const Controls& controls, StereoBlock& out);

private:
    struct Voice
    {
        float drive = 0.f;
        Ramp gain;
        std::array<float, 3> phases {};
    };

    Timing timing;
    std::array<Voice, 5> voices;
};

// Layer 2: four-note chords, two banks crossfading, opening up in the finale.
class Pad
{
public:
    void prepare(const Timing& newTiming) { timing = newTiming; }
    void reset();
    void play(const Chord& chord);
    void render(const Controls& controls, StereoBlock& out);

private:
    static constexpr auto oscillatorsPerNote = std::size_t {3};

    struct Note
    {
        float hz = 146.8f;
        std::array<float, oscillatorsPerNote> phases {};
    };

    struct Bank
    {
        std::array<Note, 4> notes;
        Ramp gain;
    };

    Timing timing;
    std::array<Bank, 2> banks;
    std::array<Svf, 4> filters;
    std::size_t current = 0;
    bool playing = false;
    double seconds = 0.0;
};

// A round, gliding bass under the chords.
class Bass
{
public:
    void prepare(const Timing& newTiming) { timing = newTiming; }
    void reset();
    void play(float hz, float velocity);
    void render(const Controls& controls, StereoBlock& out);

private:
    Timing timing;
    float target = lowestD;
    float hz = lowestD;
    float drive = 0.f;
    float phase = 0.f;
    Ramp gain;
};

// Layer 3: a high choir of sines that flicker in and out with the harmony.
class Shimmer
{
public:
    void prepare(const Timing& newTiming) { timing = newTiming; }
    void reset(Rng& rng);
    void play(const Chord& newChord) { chord = &newChord; }
    void render(const Controls& controls, Rng& rng, StereoBlock& out);

private:
    static constexpr auto voiceCount = std::size_t {10};

    struct Voice
    {
        float phase = 0.f;
        float twinPhase = 0.f;
        Ramp gain;
        Drift drift;
    };

    Timing timing;
    const Chord* chord = &chords[0];
    std::array<Voice, voiceCount> voices;
};

// The rise into a round's completion, and the deep soft drum it lands on.
class Swell
{
public:
    void prepare(const Timing& newTiming) { timing = newTiming; }
    void reset();
    void rise(float strength, float seconds);
    void land(float strength);
    void render(Rng& rng, StereoBlock& out);

private:
    Timing timing;
    float riseStrength = 0.f;
    float riseProgress = 0.f;
    float riseSeconds = 1.f;
    bool rising = false;
    std::array<Svf, 2> filters;
    Ramp airGain;
    Ramp toneGain;
    std::array<float, 3> tonePhases {};

    float boomDrive = 0.f;
    float boomPitch = 0.f;
    float boomPhase = 0.f;
    float boomDecay = 1.f;
    Ramp boomGain;
};
} // namespace Litho::Music
