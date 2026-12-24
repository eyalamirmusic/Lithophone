#pragma once

#include <litho_Music/Dsp.h>

namespace Litho::Music
{
struct PluckNote
{
    float hz = 440.f;
    float velocity = 1.f;
    float brightness = 0.5f;
    float pan = 0.f;
    float seconds = 3.f;
};

// Karplus-Strong string: a shaped noise burst in a tuned, damped loop.
class PluckVoice
{
public:
    void prepare(const Timing& timing);
    void stop() { samplesLeft = 0; }
    void start(const PluckNote& note, Rng& rng);
    void render(StereoBlock& out);

    bool isActive() const { return samplesLeft > 0; }

private:
    std::vector<float> loop;
    float sampleRate = 48000.f;
    Pan pan;
    int length = 1;
    int index = 0;
    int samplesLeft = 0;
    float feedback = 0.f;
    float damping = 0.f;
    float lastInput = 0.f;
    float allpass = 0.f;
    float allpassInput = 0.f;
    float allpassOutput = 0.f;
    float attack = 0.f;
    float attackStep = 0.f;
};

struct BellNote
{
    float hz = 880.f;
    float level = 1.f;
    float pan = 0.f;
    float seconds = 4.f;
    float metal = 0.4f;
};

// Three decaying partials, each a rotating phasor.
class BellVoice
{
public:
    void prepare(const Timing& timing) { sampleRate = timing.sampleRate; }
    void stop() { samplesLeft = 0; }
    void start(const BellNote& note);
    void render(StereoBlock& out);

    bool isActive() const { return samplesLeft > 0; }

private:
    struct Partial
    {
        float real = 0.f;
        float imaginary = 0.f;
        float stepReal = 0.f;
        float stepImaginary = 0.f;
    };

    std::array<Partial, 3> partials;
    Pan pan;
    float sampleRate = 48000.f;
    float attack = 0.f;
    float attackStep = 0.f;
    int samplesLeft = 0;
};

// A note that finds every voice busy is dropped, never stolen, so nothing clicks.
template <typename Voice, std::size_t count>
class VoicePool
{
public:
    void prepare(const Timing& timing)
    {
        for (auto& voice: voices)
            voice.prepare(timing);
    }

    void reset()
    {
        for (auto& voice: voices)
            voice.stop();
    }

    template <typename... Args>
    void start(Args&&... args)
    {
        for (auto& voice: voices)
        {
            if (!voice.isActive())
            {
                voice.start(args...);
                return;
            }
        }
    }

    void render(StereoBlock& out)
    {
        for (auto& voice: voices)
            if (voice.isActive())
                voice.render(out);
    }

private:
    std::array<Voice, count> voices;
};

// Two broad resonances that give the bare strings a wooden body.
class PluckBody
{
public:
    void prepare(const Timing& timing);
    void reset();
    void process(StereoBlock& block);

private:
    std::array<Svf, 2> low;
    std::array<Svf, 2> high;
};
} // namespace Litho::Music
