#pragma once

#include <litho_Music/Dsp.h>

namespace Litho::Music
{
// Eight modulated, damped delay lines mixed through a Hadamard matrix, fed by
// allpass diffusers.
class Reverb
{
public:
    void prepare(const Timing& newTiming);
    void reset();

    // Replaces the send with the reverb's return.
    void process(StereoBlock& block, float decaySeconds);

private:
    static constexpr auto lineCount = std::size_t {8};
    static constexpr auto diffuserCount = std::size_t {3};

    struct Diffuser
    {
        float process(float input);

        DelayLine line;
        int delay = 1;
    };

    struct Line
    {
        DelayLine delay;
        float length = 1.f;
        float damped = 0.f;
        float modulation = 0.f;
        float phase = 0.f;
    };

    Timing timing;
    std::array<std::array<Diffuser, diffuserCount>, 2> diffusers;
    std::array<Line, lineCount> lines;
    std::array<float, 2> rumble {};
};

// Ping-pong echo, a dotted eighth apart.
class Echo
{
public:
    void prepare(const Timing& timing, float seconds);
    void reset();
    void process(const StereoBlock& input, StereoBlock& out, float level);

private:
    std::array<DelayLine, 2> lines;
    std::array<float, 2> damped {};
    int delay = 1;
    float damping = 0.5f;
};
} // namespace Litho::Music
