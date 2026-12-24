#pragma once

#include <litho_Music/Dsp.h>

namespace Litho::Music
{
// Wind over the rim: two gusting noise bands, grass hiss and a faint whistle.
class Wind
{
public:
    void prepare(const Timing& newTiming) { timing = newTiming; }
    void reset(Rng& rng);
    void render(const Controls& controls, Rng& rng, StereoBlock& out);

private:
    struct Channel
    {
        Drift slow;
        Drift quick;
        Drift tone;
        Svf body;
        Svf hiss;
        Svf whistle;
        Ramp bodyGain;
        Ramp hissGain;
        Ramp whistleGain;
    };

    Timing timing;
    Drift gusts;
    std::array<Channel, 2> channels;
};

// Small waves on the pool's shore, with the odd bubble.
class Water
{
public:
    void prepare(const Timing& newTiming) { timing = newTiming; }
    void reset(Rng& rng);
    void render(const Controls& controls, Rng& rng, StereoBlock& out);

private:
    struct Lap
    {
        float wait = 1.f;
        float age = 10.f;
        float rise = 0.3f;
        float fall = 0.6f;
        float level = 0.f;
        Pan pan;
        Svf filter;
        Ramp gain;
    };

    struct Bubble
    {
        float age = 1.f;
        float length = 0.f;
        float hz = 700.f;
        float level = 0.f;
        float phase = 0.f;
        Pan pan;
        Ramp gain;
    };

    void startBubble(Rng& rng, float level);

    Timing timing;
    std::array<Lap, 3> laps;
    std::array<Bubble, 6> bubbles;
};

// Seven singers with their own pitch, place and rhythm; each stops for good at its
// own point in the dawn.
class Crickets
{
public:
    void prepare(const Timing& newTiming) { timing = newTiming; }
    void reset(Rng& rng);
    void render(const Controls& controls, Rng& rng, StereoBlock& out);

private:
    struct Singer
    {
        bool trills = false;
        float hz = 4500.f;
        float level = 1.f;
        float quietsAt = 0.5f;
        float pulsePeriod = 0.03f;
        float restSeconds = 0.6f;
        Pan pan;

        int pulsesLeft = 0;
        float pulseLevel = 1.f;
        float timer = 0.f;
        float phase = 0.f;
        Ramp gain;
    };

    Timing timing;
    std::array<Singer, 7> singers;
};
} // namespace Litho::Music
