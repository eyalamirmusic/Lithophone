#pragma once

#include "Dsp.h"
#include "Types.h"

#include <vector>

namespace Litho::Audio
{
// What the voices of one chunk add up to.
struct Mix
{
    void clear() noexcept
    {
        left.fill(0.f);
        right.fill(0.f);
        reverbLeft.fill(0.f);
        reverbRight.fill(0.f);
        echo.fill(0.f);
    }

    Chunk left {};
    Chunk right {};
    Chunk reverbLeft {};
    Chunk reverbRight {};
    Chunk echo {};
};

struct Placement
{
    float left = 0.f;
    float right = 0.f;
    float reverb = 0.f;
    float cutoff = 20000.f;
};

// Hearing a point in the world: equal-power pan, distance gain, air absorption, and a
// reverb send that falls more slowly than the direct sound. Distance never takes the
// gain below `floor`: what the player must hear from anywhere gets a high one.
Placement place(const Listener& listener,
                const Vec3& position,
                float floor = 0.16f) noexcept;

// A fixed place on the stage, for sounds outside the world.
Placement placeOnStage(float pan, float reverb) noexcept;

// Moves a mono signal through a Placement without zipper noise.
class Spatializer
{
public:
    void reset() noexcept;

    // `width` is an optional side signal: added on the left, taken from the right.
    void process(const float* mono,
                 const float* width,
                 int numSamples,
                 const Placement& target,
                 float echoSend,
                 float sampleRate,
                 Mix& mix) noexcept;

    float lastLeft() const noexcept { return leftSample; }
    float lastRight() const noexcept { return rightSample; }

private:
    Placement current;
    std::array<OnePole, 2> air;
    OnePole sideAir;
    bool fresh = true;
    float leftSample = 0.f;
    float rightSample = 0.f;
};

class DelayLine
{
public:
    void setMaximum(int numSamples);
    void clear() noexcept;

    void write(float value) noexcept
    {
        samples[position] = value;
        position = (position + 1) & mask;
    }

    // 1 is the newest sample written.
    float read(int delay) const noexcept
    {
        return samples[(position - static_cast<std::size_t>(delay)) & mask];
    }

    float readBetween(float delay) const noexcept
    {
        auto whole = static_cast<int>(delay);
        auto fraction = delay - static_cast<float>(whole);
        auto newer = read(whole);
        return newer + fraction * (read(whole + 1) - newer);
    }

private:
    std::vector<float> samples {0.f, 0.f};
    std::size_t mask = 1;
    std::size_t position = 0;
};

// Fades to silence and back while whatever feeds it drains.
class Choke
{
public:
    void trigger(float sampleRate) noexcept
    {
        remaining = static_cast<int>(0.42f * sampleRate);
    }

    void reset() noexcept
    {
        remaining = 0;
        gain = 1.f;
    }

    // The gain at the end of the next chunk.
    float advance(int numSamples, float sampleRate) noexcept
    {
        auto closing = remaining > 0;
        remaining = std::max(remaining - numSamples, 0);

        auto step = static_cast<float>(numSamples);
        auto time = closing ? 0.05f : 0.08f;
        gain += approachFactor(time, sampleRate, step) * ((closing ? 0.f : 1.f) - gain);
        return gain;
    }

    bool isClosing() const noexcept { return remaining > 0; }
    float current() const noexcept { return gain; }

private:
    int remaining = 0;
    float gain = 1.f;
};

// The rocky bowl: diffusers into eight modulated delay lines with a Householder
// feedback matrix and dark damping. Sleeps when it falls silent.
class Reverb
{
public:
    void prepare(float sampleRateToUse);
    void choke() noexcept { choker.trigger(sampleRate); }

    void process(const float* inputLeft,
                 const float* inputRight,
                 float* outputLeft,
                 float* outputRight,
                 int numSamples) noexcept;

private:
    static constexpr auto numLines = 8u;
    static constexpr auto numDiffusers = 4u;

    struct Line
    {
        DelayLine delay;
        OnePole damping;
        float length = 0.f;
        float gain = 0.f;
        float chokedGain = 0.f;
        float phase = 0.f;
        float phaseStep = 0.f;
        float offset = 0.f;
    };

    struct Diffuser
    {
        float process(float input) noexcept;

        DelayLine delay;
        int length = 1;
    };

    using Diffusers = std::array<Diffuser, numDiffusers>;

    float sampleRate = 48000.f;
    std::array<Line, numLines> lines;
    std::array<Diffusers, 2> diffusers;
    std::array<DelayLine, 2> preDelays;
    int preDelay = 1;
    std::array<OnePole, 2> lowCut;
    Choke choker;
    int quietSamples = 0;
    bool asleep = true;
};

// The slap coming back from the cliffs, one side a little later than the other.
class CliffEcho
{
public:
    void prepare(float sampleRateToUse);
    void choke() noexcept { choker.trigger(sampleRate); }

    // Adds the echo to the dry mix and to the reverb's input.
    void process(Mix& mix, int numSamples) noexcept;

private:
    float sampleRate = 48000.f;
    std::array<DelayLine, 2> delays;
    std::array<int, 2> lengths {1, 1};
    std::array<OnePole, 2> highCut;
    std::array<OnePole, 2> lowCut;
    Choke choker;
    int quietSamples = 0;
    bool asleep = true;
};

// Master stage: a rumble filter, a fast limiter and a soft ceiling just below full
// scale.
class Limiter
{
public:
    static constexpr auto ceiling = 0.98f;

    void prepare(float sampleRate) noexcept;
    void process(float* left, float* right, int numSamples) noexcept;

    // Of the latest block.
    float lowestGain() const noexcept { return lowest; }

private:
    float lowest = 1.f;
    std::array<OnePole, 2> rumble;
    float attack = 1.f;
    float release = 1.f;
    float reduction = 1.f;
};
} // namespace Litho::Audio
