#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace Litho::Audio
{
// Voices render in chunks of at most this many samples; gains and sweeps move once
// per chunk and are ramped inside it.
inline constexpr auto chunkSize = 64;

using Chunk = std::array<float, chunkSize>;

inline constexpr auto twoPi = 2.f * std::numbers::pi_v<float>;

class Random
{
public:
    explicit Random(std::uint32_t seed = 1) noexcept
        : state(seed * 2654435761u + 1u)
    {
        if (state == 0)
            state = 1;
    }

    std::uint32_t bits() noexcept
    {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }

    // [0, 1)
    float unit() noexcept { return static_cast<float>(bits() >> 8) * 0x1p-24f; }

    // [-1, 1)
    float bipolar() noexcept { return unit() * 2.f - 1.f; }

    float range(float low, float high) noexcept
    {
        return low + (high - low) * unit();
    }

    // A factor up to `amount` either side of 1.
    float vary(float amount) noexcept { return 1.f + amount * bipolar(); }

    int below(int count) noexcept
    {
        return std::min(static_cast<int>(unit() * static_cast<float>(count)),
                        count - 1);
    }

private:
    std::uint32_t state;
};

// Per-sample factor that loses 60 dB in `seconds`.
inline float decayFactor(float seconds, float sampleRate) noexcept
{
    return std::exp(-6.907755f / std::max(seconds * sampleRate, 1.f));
}

// How far a one-pole moves toward its target in `steps` steps of 1 / rate.
inline float approachFactor(float timeConstant, float rate, float steps) noexcept
{
    return 1.f - std::exp(-steps / std::max(timeConstant * rate, 1e-3f));
}

class OnePole
{
public:
    void setCutoff(float hertz, float sampleRate) noexcept
    {
        coefficient = 1.f - std::exp(-twoPi * hertz / sampleRate);
    }

    void reset() noexcept { state = 0.f; }

    float low(float input) noexcept
    {
        state += coefficient * (input - state);
        return state;
    }

    float high(float input) noexcept { return input - low(input); }

private:
    float coefficient = 1.f;
    float state = 0.f;
};

enum class FilterShape
{
    Low,
    Band,
    High
};

// Trapezoidal state-variable filter: stable while its cutoff sweeps.
class Svf
{
public:
    void set(float hertz, float q, float sampleRate) noexcept
    {
        auto cutoff = std::clamp(hertz, 10.f, sampleRate * 0.45f);
        g = std::tan(std::numbers::pi_v<float> * cutoff / sampleRate);
        k = 1.f / q;
        a1 = 1.f / (1.f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    void reset() noexcept
    {
        first = 0.f;
        second = 0.f;
    }

    float process(float input, FilterShape shape) noexcept
    {
        auto v3 = input - second;
        auto v1 = a1 * first + a2 * v3;
        auto v2 = second + a2 * first + a3 * v3;
        first = 2.f * v1 - first;
        second = 2.f * v2 - second;

        if (shape == FilterShape::Low)
            return v2;

        return shape == FilterShape::Band ? k * v1 : input - k * v1 - v2;
    }

private:
    float g = 0.f;
    float k = 1.f;
    float a1 = 1.f;
    float a2 = 0.f;
    float a3 = 0.f;
    float first = 0.f;
    float second = 0.f;
};

struct Mode
{
    float frequency = 0.f;
    float t60 = 0.f;
    float gain = 0.f;
};

// Decaying complex rotators, one per mode, all driven by one excitation signal. New
// energy adds to what still rings, so a restrike never clicks.
template <int NumModes>
class ModalBank
{
public:
    static constexpr auto numModes = NumModes;

    void clear() noexcept
    {
        real.fill(0.f);
        imaginary.fill(0.f);
    }

    void setModes(const std::array<Mode, NumModes>& modes, float sampleRate) noexcept
    {
        for (auto i = 0; i < NumModes; ++i)
        {
            auto& mode = modes[static_cast<std::size_t>(i)];
            auto index = static_cast<std::size_t>(i);
            auto audible = mode.gain != 0.f && mode.frequency > 0.f
                           && mode.frequency < sampleRate * 0.45f;
            auto radius = audible ? decayFactor(mode.t60, sampleRate) : 0.f;
            auto angle = twoPi * mode.frequency / sampleRate;

            cosine[index] = radius * std::cos(angle);
            sine[index] = radius * std::sin(angle);
            gains[index] = audible ? mode.gain : 0.f;
        }
    }

    void kick(int mode, float amount) noexcept
    {
        auto index = static_cast<std::size_t>(mode);
        real[index] += amount * gains[index];
    }

    // Adds to `output`. `damping` is an extra per-sample factor, 1 for none.
    void process(const float* excitation,
                 float* output,
                 int numSamples,
                 float damping) noexcept
    {
        auto re = real;
        auto im = imaginary;
        auto c = cosine;
        auto s = sine;

        for (auto i = 0u; i < c.size(); ++i)
        {
            c[i] *= damping;
            s[i] *= damping;
        }

        for (auto n = 0; n < numSamples; ++n)
        {
            auto input = excitation[n];

            for (auto i = 0u; i < re.size(); ++i)
            {
                auto x = re[i] + input * gains[i];
                auto y = im[i];
                re[i] = x * c[i] - y * s[i];
                im[i] = x * s[i] + y * c[i];
            }

            output[n] += sum(im);
        }

        real = re;
        imaginary = im;
    }

    // The ring's amplitude, without the ripple of its waveform.
    float amplitude() const noexcept
    {
        auto energy = 0.f;

        for (auto i = 0u; i < real.size(); ++i)
            energy += real[i] * real[i] + imaginary[i] * imaginary[i];

        return std::sqrt(energy);
    }

private:
    using Lanes = std::array<float, NumModes>;

    static float sum(const Lanes& values) noexcept
    {
        auto parts = std::array<float, 4> {};

        for (auto i = 0u; i < values.size(); i += 4)
            for (auto lane = 0u; lane < 4; ++lane)
                parts[lane] += values[i + lane];

        return (parts[0] + parts[1]) + (parts[2] + parts[3]);
    }

    alignas(16) Lanes real {};
    alignas(16) Lanes imaginary {};
    alignas(16) Lanes cosine {};
    alignas(16) Lanes sine {};
    alignas(16) Lanes gains {};
};

// A contact: a smooth unit-area push whose width sets the brightness, plus a burst
// of noise for the grain of the surfaces.
struct Contact
{
    float strength = 0.f;
    float width = 0.001f;
    float noise = 0.f;
    float noiseSeconds = 0.01f;
};

class Exciter
{
public:
    void start(const Contact& contact, float sampleRate) noexcept
    {
        pulseLength = std::max(contact.width * sampleRate, 2.f);
        pulseGain = contact.strength / pulseLength;
        noiseFactor = decayFactor(contact.noiseSeconds, sampleRate);
        noiseGain =
            contact.noise * std::sqrt(6.9f / (contact.noiseSeconds * sampleRate));
        position = 0;
        length = static_cast<int>(
            std::max(pulseLength, contact.noiseSeconds * sampleRate * 1.3f));
    }

    void stop() noexcept { length = 0; }
    bool isActive() const noexcept { return position < length; }

    void addTo(float* output, int numSamples, Random& random) noexcept
    {
        for (auto n = 0; n < numSamples && position < length; ++n, ++position)
        {
            auto time = static_cast<float>(position) + 0.5f;

            if (time < pulseLength)
                output[n] += pulseGain * (1.f - std::cos(twoPi * time / pulseLength));

            output[n] += noiseGain * random.bipolar();
            noiseGain *= noiseFactor;
        }
    }

private:
    float pulseLength = 1.f;
    float pulseGain = 0.f;
    float noiseGain = 0.f;
    float noiseFactor = 0.f;
    int position = 0;
    int length = 0;
};

// Rises smoothly after each trigger, then dies away; triggers add up.
class SwellEnvelope
{
public:
    void setTimes(float attack, float t60, float sampleRate) noexcept
    {
        rise = approachFactor(attack, sampleRate, 1.f);
        fall = decayFactor(t60, sampleRate);
    }

    void trigger(float level) noexcept
    {
        energy = std::min(energy + level, 1.5f);
    }

    void reset() noexcept
    {
        energy = 0.f;
        middle = 0.f;
        value = 0.f;
    }

    void scale(float amount) noexcept
    {
        energy *= amount;
        middle *= amount;
        value *= amount;
    }

    float next() noexcept
    {
        energy *= fall;
        middle += rise * (energy - middle);
        value += rise * (middle - value);
        return value;
    }

    float current() const noexcept { return value; }
    bool isSilent() const noexcept { return energy + middle + value < 3e-5f; }

private:
    float rise = 1.f;
    float fall = 0.f;
    float energy = 0.f;
    float middle = 0.f;
    float value = 0.f;
};

// A sine oscillator as a rotator.
class Rotator
{
public:
    void setFrequency(float hertz, float sampleRate) noexcept
    {
        auto angle = twoPi * hertz / sampleRate;
        cosine = std::cos(angle);
        sine = std::sin(angle);
    }

    void setPhase(float cycles) noexcept
    {
        x = std::cos(twoPi * cycles);
        y = std::sin(twoPi * cycles);
    }

    float next() noexcept
    {
        auto nextX = x * cosine - y * sine;
        y = x * sine + y * cosine;
        x = nextX;
        return y;
    }

    // Once per chunk: rounding would slowly change the amplitude.
    void normalize() noexcept
    {
        auto correction = 1.5f - 0.5f * (x * x + y * y);
        x *= correction;
        y *= correction;
    }

private:
    float x = 1.f;
    float y = 0.f;
    float cosine = 1.f;
    float sine = 0.f;
};
} // namespace Litho::Audio
