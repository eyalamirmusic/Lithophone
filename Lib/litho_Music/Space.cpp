#include <litho_Music/Space.h>

namespace Litho::Music
{
namespace
{
constexpr auto modulationSeconds = 0.00017f;

void hadamard(std::array<float, 8>& values)
{
    for (auto stride = std::size_t {1}; stride < values.size(); stride *= 2)
    {
        for (auto start = std::size_t {0}; start < values.size();
             start += 2 * stride)
        {
            for (auto i = start; i < start + stride; ++i)
            {
                auto a = values[i];
                auto b = values[i + stride];
                values[i] = a + b;
                values[i + stride] = a - b;
            }
        }
    }
}
} // namespace

float Reverb::Diffuser::process(float input)
{
    constexpr auto gain = 0.62f;
    auto delayed = line.read(delay - 1);
    auto fed = input + gain * delayed;
    line.push(fed);
    return delayed - gain * fed;
}

void Reverb::prepare(const Timing& newTiming)
{
    static constexpr auto lineSeconds = std::array {
        0.0309f, 0.0373f, 0.0447f, 0.0531f, 0.0617f, 0.0709f, 0.0814f, 0.0919f};
    static constexpr auto diffuserSeconds =
        std::array {std::array {0.0047f, 0.0089f, 0.0137f},
                    std::array {0.0053f, 0.0083f, 0.0149f}};

    timing = newTiming;

    for (auto channel = std::size_t {0}; channel < diffusers.size(); ++channel)
    {
        for (auto i = std::size_t {0}; i < diffuserCount; ++i)
        {
            auto& diffuser = diffusers[channel][i];
            diffuser.delay = (int) (diffuserSeconds[channel][i] * timing.sampleRate);
            diffuser.line.prepare(diffuser.delay);
        }
    }

    for (auto i = std::size_t {0}; i < lineCount; ++i)
    {
        lines[i].length = lineSeconds[i] * timing.sampleRate;
        lines[i].delay.prepare(
            (int) ((lineSeconds[i] + 4.f * modulationSeconds) * timing.sampleRate));
    }
}

void Reverb::reset()
{
    for (auto& channel: diffusers)
        for (auto& diffuser: channel)
            diffuser.line.reset();

    for (auto i = std::size_t {0}; i < lineCount; ++i)
    {
        lines[i].delay.reset();
        lines[i].damped = 0.f;
        lines[i].modulation = 0.f;
        lines[i].phase = (float) i / (float) lineCount;
    }

    rumble = {};
}

void Reverb::process(StereoBlock& block, float decaySeconds)
{
    auto depth = modulationSeconds * timing.sampleRate;
    auto damping = 1.f - std::exp(-6.2831853f * 5200.f / timing.sampleRate);
    auto rumbleShare = 1.f - std::exp(-6.2831853f * 140.f / timing.sampleRate);
    auto gains = std::array<float, lineCount> {};
    auto offsets = std::array<Ramp, lineCount> {};

    for (auto i = std::size_t {0}; i < lineCount; ++i)
    {
        auto& line = lines[i];
        auto seconds = line.length / timing.sampleRate;
        gains[i] = 0.35355339f * std::pow(0.001f, seconds / decaySeconds);

        offsets[i].value = line.modulation;
        line.phase = wrapPhase(line.phase
                               + (0.31f + 0.07f * (float) i) * timing.blockSeconds);
        line.modulation = depth * (1.f + sineTurns(line.phase));
        offsets[i].aim(line.modulation, 1.f);
    }

    for (auto n = std::size_t {0}; n < blockSize; ++n)
    {
        auto left = block.left[n] + tinyOffset;
        auto right = block.right[n] + tinyOffset;
        rumble[0] += (left - rumble[0]) * rumbleShare;
        rumble[1] += (right - rumble[1]) * rumbleShare;
        left -= 0.85f * rumble[0];
        right -= 0.85f * rumble[1];

        for (auto i = std::size_t {0}; i < diffuserCount; ++i)
        {
            left = diffusers[0][i].process(left);
            right = diffusers[1][i].process(right);
        }

        auto values = std::array<float, lineCount> {};

        for (auto i = std::size_t {0}; i < lineCount; ++i)
        {
            auto& line = lines[i];
            auto value = line.delay.read(line.length + offsets[i].next() - 1.f);
            line.damped += (value - line.damped) * damping;
            values[i] = line.damped;
        }

        block.left[n] = 0.5f * (values[0] - values[2] + values[4] - values[6]);
        block.right[n] = 0.5f * (values[1] - values[3] + values[5] - values[7]);

        hadamard(values);

        for (auto i = std::size_t {0}; i < lineCount; ++i)
            lines[i].delay.push(values[i] * gains[i]
                                + (i % 2 == 0 ? left : right) * 0.5f);
    }
}

void Echo::prepare(const Timing& timing, float seconds)
{
    delay = (int) (seconds * timing.sampleRate);
    damping = 1.f - std::exp(-6.2831853f * 2600.f / timing.sampleRate);

    for (auto& line: lines)
        line.prepare(delay);
}

void Echo::reset()
{
    for (auto& line: lines)
        line.reset();

    damped = {};
}

void Echo::process(const StereoBlock& input, StereoBlock& out, float level)
{
    constexpr auto feedback = 0.42f;

    for (auto n = std::size_t {0}; n < blockSize; ++n)
    {
        auto left = lines[0].read(delay - 1);
        auto right = lines[1].read(delay - 1);
        damped[0] += (left - damped[0]) * damping;
        damped[1] += (right - damped[1]) * damping;

        auto mono = 0.6f * (input.left[n] + input.right[n]) + tinyOffset;
        lines[0].push(mono + feedback * damped[1]);
        lines[1].push(damped[0]);
        out.add((int) n, damped[0] * level, damped[1] * level);
    }
}
} // namespace Litho::Music
