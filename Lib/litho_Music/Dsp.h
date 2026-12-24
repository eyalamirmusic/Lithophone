#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace Litho::Music
{
// Everything inside the module renders in blocks of this many samples; controls move
// once per block and ramp across it.
constexpr auto blockSize = 32;

// Keeps recursive filters out of the denormal range.
constexpr auto tinyOffset = 1.0e-15f;

struct StereoBlock
{
    void clear()
    {
        left.fill(0.f);
        right.fill(0.f);
    }

    void add(int index, float l, float r)
    {
        left[(std::size_t) index] += l;
        right[(std::size_t) index] += r;
    }

    std::array<float, blockSize> left {};
    std::array<float, blockSize> right {};
};

struct Timing
{
    void setSampleRate(double rate)
    {
        sampleRate = (float) rate;
        blockSeconds = (float) blockSize / sampleRate;
    }

    // The share of the distance to a target covered by one block.
    float glide(float seconds) const
    {
        return 1.f - std::exp(-blockSeconds / seconds);
    }

    float sampleRate = 48000.f;
    float blockSeconds = (float) blockSize / 48000.f;
};

inline float clamp01(float value)
{
    return value > 0.f ? std::min(value, 1.f) : 0.f;
}

inline float mix(float from, float to, float amount)
{
    return from + (to - from) * amount;
}

inline float smoothBetween(float low, float high, float value)
{
    auto t = clamp01((value - low) / (high - low));
    return t * t * (3.f - 2.f * t);
}

// sin(2 pi turns), accurate to about 4e-6.
inline float sineTurns(float turns)
{
    auto wrapped = turns - std::floor(turns + 0.5f);
    auto magnitude = std::abs(wrapped);
    auto folded = 0.25f - std::abs(magnitude - 0.25f);
    auto x = folded * 6.28318530718f;
    auto x2 = x * x;
    auto value =
        x
        * (1.f
           + x2
                 * (-1.f / 6.f
                    + x2 * (1.f / 120.f + x2 * (-1.f / 5040.f + x2 / 362880.f))));
    return wrapped < 0.f ? -value : value;
}

inline float wrapPhase(float phase)
{
    return phase >= 1.f ? phase - 1.f : phase;
}

inline float blepSaw(float phase, float increment)
{
    auto value = 2.f * phase - 1.f;

    if (phase < increment)
    {
        auto t = phase / increment;
        value -= t + t - t * t - 1.f;
    }
    else if (phase > 1.f - increment)
    {
        auto t = (phase - 1.f) / increment;
        value -= t * t + t + t + 1.f;
    }

    return value;
}

struct Pan
{
    // -1 is left, 1 is right, equal power.
    static Pan at(float position)
    {
        auto turns = (std::clamp(position, -1.f, 1.f) + 1.f) * 0.125f;
        return {sineTurns(0.25f + turns), sineTurns(turns)};
    }

    float left = 0.7071f;
    float right = 0.7071f;
};

class Rng
{
public:
    explicit Rng(std::uint32_t seed = 1)
        : state(seed * 747796405u + 2891336453u)
    {
        next();
    }

    std::uint32_t next()
    {
        state = state * 747796405u + 2891336453u;
        auto word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
        return (word >> 22u) ^ word;
    }

    float unit() { return (float) (next() >> 8u) * (1.f / 16777216.f); }
    float bipolar() { return unit() * 2.f - 1.f; }
    float range(float low, float high) { return low + (high - low) * unit(); }
    bool chance(float probability) { return unit() < probability; }

    // low and high are both possible.
    int integer(int low, int high)
    {
        return low + (int) (next() % (std::uint32_t) (high - low + 1));
    }

private:
    std::uint32_t state;
};

// A control that moves once per block and is read once per sample.
struct Ramp
{
    void aim(float target, float share)
    {
        step = (target - value) * share * (1.f / (float) blockSize);
    }

    float next() { return value += step; }

    void set(float newValue)
    {
        value = newValue;
        step = 0.f;
    }

    float value = 0.f;
    float step = 0.f;
};

// Smooth random motion in 0..1, advanced once per block.
class Drift
{
public:
    void reset(Rng& rng, float newRateHz)
    {
        rateHz = newRateHz;
        from = rng.unit();
        to = rng.unit();
        phase = rng.unit();
    }

    float advance(Rng& rng, float seconds)
    {
        phase += rateHz * seconds;

        if (phase >= 1.f)
        {
            phase -= 1.f;
            from = to;
            to = rng.unit();
        }

        return mix(from, to, phase * phase * (3.f - 2.f * phase));
    }

private:
    float rateHz = 1.f;
    float from = 0.f;
    float to = 0.f;
    float phase = 0.f;
};

// Topology-preserving state variable filter; band has unity gain at its centre.
class Svf
{
public:
    void set(float hz, float q, float sampleRate)
    {
        auto g = std::tan(3.14159265f * std::min(hz / sampleRate, 0.45f));
        k = 1.f / q;
        a1 = 1.f / (1.f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    void reset() { first = second = 0.f; }

    float low(float input)
    {
        process(input);
        return lowOut;
    }

    float band(float input)
    {
        process(input);
        return bandOut * k;
    }

    float high(float input)
    {
        process(input);
        return input - k * bandOut - lowOut;
    }

private:
    void process(float input)
    {
        auto v3 = input + tinyOffset - second;
        bandOut = a1 * first + a2 * v3;
        lowOut = second + a2 * first + a3 * v3;
        first = 2.f * bandOut - first;
        second = 2.f * lowOut - second;
    }

    float k = 1.f;
    float a1 = 1.f;
    float a2 = 0.f;
    float a3 = 0.f;
    float first = 0.f;
    float second = 0.f;
    float bandOut = 0.f;
    float lowOut = 0.f;
};

class DelayLine
{
public:
    void prepare(int maxDelay)
    {
        auto size = 1;

        while (size < maxDelay + 4)
            size *= 2;

        buffer.assign((std::size_t) size, 0.f);
        mask = size - 1;
        head = 0;
    }

    void reset() { std::fill(buffer.begin(), buffer.end(), 0.f); }

    void push(float value)
    {
        head = (head + 1) & mask;
        buffer[(std::size_t) head] = value;
    }

    // read(0) is the last pushed sample.
    float read(int delay) const
    {
        return buffer[(std::size_t) ((head - delay) & mask)];
    }

    float read(float delay) const
    {
        auto whole = (int) delay;
        return mix(read(whole), read(whole + 1), delay - (float) whole);
    }

private:
    std::vector<float> buffer;
    int mask = 0;
    int head = 0;
};

// What the musical state asks of every voice, updated once per block.
struct Controls
{
    float dawn = 0.f;
    float calling = 0.f;
    float arpeggio = 0.f;
    float harmony = 0.f;
    float bloom = 0.f;
};
} // namespace Litho::Music
