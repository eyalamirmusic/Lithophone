#include "Space.h"

namespace Litho::Audio
{
namespace
{
// About how far the camera hangs behind Pip: nothing gets louder closer than that.
constexpr auto referenceDistance = 5.f;

float peakOf(const float* samples, int numSamples) noexcept
{
    auto peak = 0.f;

    for (auto n = 0; n < numSamples; ++n)
        peak = std::max(peak, std::abs(samples[n]));

    return peak;
}
} // namespace

Placement placeOnStage(float pan, float reverb) noexcept
{
    auto angle = (std::clamp(pan, -1.f, 1.f) + 1.f) * twoPi * 0.125f;
    return {std::cos(angle), std::sin(angle), reverb, 20000.f};
}

Placement place(const Listener& listener, const Vec3& position, float floor) noexcept
{
    using namespace eacp::Maths;

    auto offset = position - listener.position;
    auto range = length(offset);
    auto direction = range > 1e-3f ? offset * (1.f / range) : Vec3 {};
    auto right = normalize(cross(listener.forward, listener.up));
    auto ahead = dot(direction, normalize(listener.forward));

    // A source inside the listener's head has no side.
    auto pan = dot(direction, right) * std::min(range, 1.f) * 0.92f;
    auto reach = std::max(range, referenceDistance);
    auto gain = std::max(referenceDistance / reach, floor);
    auto behind = std::max(-ahead, 0.f) * std::min(range * 0.25f, 1.f);

    auto air = 17000.f * std::exp(-(reach - referenceDistance) / 16.f);
    auto placement = placeOnStage(pan, 0.f);
    auto direct = gain * (1.f - 0.18f * behind);
    placement.left *= direct;
    placement.right *= direct;
    placement.cutoff = std::max(air * (1.f - 0.45f * behind), 1100.f);
    placement.reverb = std::sqrt(gain) * (0.2f + 0.45f * range / (range + 14.f));
    return placement;
}

void Spatializer::reset() noexcept
{
    current = {};
    fresh = true;
    leftSample = 0.f;
    rightSample = 0.f;
    sideAir.reset();

    for (auto& filter: air)
        filter.reset();
}

void Spatializer::process(const float* mono,
                          const float* width,
                          int numSamples,
                          const Placement& target,
                          float echoSend,
                          float sampleRate,
                          Mix& mix) noexcept
{
    if (fresh)
    {
        current = target;
        fresh = false;
    }

    auto approach =
        approachFactor(0.012f, sampleRate, static_cast<float>(numSamples));
    auto step = 1.f / static_cast<float>(numSamples);
    auto start = current;

    current.left += approach * (target.left - current.left);
    current.right += approach * (target.right - current.right);
    current.reverb += approach * (target.reverb - current.reverb);
    current.cutoff += approach * (target.cutoff - current.cutoff);

    for (auto& filter: air)
        filter.setCutoff(current.cutoff, sampleRate);

    sideAir.setCutoff(current.cutoff, sampleRate);

    auto leftGain = start.left;
    auto rightGain = start.right;
    auto reverbGain = start.reverb;
    auto leftStep = (current.left - start.left) * step;
    auto rightStep = (current.right - start.right) * step;
    auto reverbStep = (current.reverb - start.reverb) * step;

    for (auto n = 0; n < numSamples; ++n)
    {
        leftGain += leftStep;
        rightGain += rightStep;
        reverbGain += reverbStep;

        auto value = air[1].low(air[0].low(mono[n]));
        auto side = width != nullptr ? sideAir.low(width[n]) : 0.f;
        leftSample = (value + side) * leftGain;
        rightSample = (value - side) * rightGain;

        auto i = static_cast<std::size_t>(n);
        mix.left[i] += leftSample;
        mix.right[i] += rightSample;
        mix.reverbLeft[i] += value * reverbGain + 0.25f * leftSample;
        mix.reverbRight[i] += value * reverbGain + 0.25f * rightSample;
        mix.echo[i] += value * reverbGain * echoSend;
    }
}

void DelayLine::setMaximum(int numSamples)
{
    auto size = std::size_t {4};

    while (size < static_cast<std::size_t>(numSamples) + 2)
        size *= 2;

    samples.assign(size, 0.f);
    mask = size - 1;
    position = 0;
}

void DelayLine::clear() noexcept
{
    std::fill(samples.begin(), samples.end(), 0.f);
}

float Reverb::Diffuser::process(float input) noexcept
{
    constexpr auto amount = 0.62f;

    auto delayed = delay.read(length);
    auto fed = input + amount * delayed;
    delay.write(fed);
    return delayed - amount * fed;
}

void Reverb::prepare(float sampleRateToUse)
{
    constexpr auto lineSeconds = std::array {
        0.0437f, 0.0509f, 0.0587f, 0.0653f, 0.0739f, 0.0827f, 0.0911f, 0.1013f};
    constexpr auto diffuserSeconds = std::array {0.0047f, 0.0071f, 0.0113f, 0.0157f};
    constexpr auto decaySeconds = 3.5f;

    sampleRate = sampleRateToUse;

    for (auto i = 0u; i < numLines; ++i)
    {
        auto& line = lines[i];
        line.length = lineSeconds[i] * sampleRate;
        line.delay.setMaximum(static_cast<int>(line.length + 0.002f * sampleRate));
        line.damping.reset();
        line.damping.setCutoff(3600.f, sampleRate);
        line.gain = std::pow(decayFactor(decaySeconds, sampleRate), line.length);
        line.chokedGain = std::pow(decayFactor(0.25f, sampleRate), line.length);
        line.phase = static_cast<float>(i) / static_cast<float>(numLines);
        line.phaseStep = (0.11f + 0.037f * static_cast<float>(i)) / sampleRate;
        line.offset = 0.f;
    }

    for (auto side = 0u; side < 2; ++side)
    {
        for (auto i = 0u; i < numDiffusers; ++i)
        {
            auto& diffuser = diffusers[side][i];
            auto stretch = side == 0 ? 1.f : 1.13f;
            diffuser.length =
                static_cast<int>(diffuserSeconds[i] * stretch * sampleRate);
            diffuser.delay.setMaximum(diffuser.length);
        }

        preDelay = static_cast<int>(0.024f * sampleRate);
        preDelays[side].setMaximum(preDelay);
        lowCut[side].reset();
        lowCut[side].setCutoff(140.f, sampleRate);
    }

    choker.reset();
    quietSamples = 0;
    asleep = true;
}

void Reverb::process(const float* inputLeft,
                     const float* inputRight,
                     float* outputLeft,
                     float* outputRight,
                     int numSamples) noexcept
{
    constexpr auto silence = 2e-6f;
    constexpr auto wet = 0.42f;

    auto startGain = choker.current();
    auto choking = choker.isClosing();
    auto endGain = choker.advance(numSamples, sampleRate);

    auto inputPeak =
        std::max(peakOf(inputLeft, numSamples), peakOf(inputRight, numSamples));

    if (inputPeak > silence)
        asleep = false;

    if (asleep)
        return;

    auto step = 1.f / static_cast<float>(numSamples);

    for (auto& line: lines)
    {
        line.phase += line.phaseStep * static_cast<float>(numSamples);
        line.phase -= std::floor(line.phase);
    }

    auto offsets = std::array<float, numLines> {};
    auto offsetSteps = std::array<float, numLines> {};
    auto gains = std::array<float, numLines> {};

    for (auto i = 0u; i < numLines; ++i)
    {
        auto& line = lines[i];
        auto target =
            line.length + std::sin(twoPi * line.phase) * 0.0004f * sampleRate;
        offsets[i] = line.offset > 0.f ? line.offset : target;
        offsetSteps[i] = (target - offsets[i]) * step;
        gains[i] = choking ? line.chokedGain : line.gain;
        line.offset = target;
    }

    auto peak = 0.f;

    for (auto n = 0; n < numSamples; ++n)
    {
        auto left = preDelays[0].read(preDelay);
        auto right = preDelays[1].read(preDelay);
        preDelays[0].write(lowCut[0].high(inputLeft[n]));
        preDelays[1].write(lowCut[1].high(inputRight[n]));

        for (auto& diffuser: diffusers[0])
            left = diffuser.process(left);

        for (auto& diffuser: diffusers[1])
            right = diffuser.process(right);

        auto taps = std::array<float, numLines> {};
        auto sum = 0.f;

        for (auto i = 0u; i < numLines; ++i)
        {
            offsets[i] += offsetSteps[i];
            auto raw = lines[i].delay.readBetween(offsets[i]);
            taps[i] = lines[i].damping.low(raw) * gains[i];
            sum += taps[i];
        }

        auto reflected = sum * (2.f / static_cast<float>(numLines));

        for (auto i = 0u; i < numLines; ++i)
            lines[i].delay.write((i % 2 == 0 ? left : right) + taps[i] - reflected);

        auto wetLeft = taps[0] - taps[2] + taps[4] - taps[6] + 0.3f * (taps[1] - taps[5]);
        auto wetRight = taps[1] - taps[3] + taps[5] - taps[7] + 0.3f * (taps[2] - taps[4]);
        auto gain =
            wet * (startGain + (endGain - startGain) * step * static_cast<float>(n));

        outputLeft[n] += wetLeft * gain;
        outputRight[n] += wetRight * gain;
        peak = std::max({peak, std::abs(wetLeft), std::abs(wetRight)});
    }

    quietSamples = peak < silence ? quietSamples + numSamples : 0;
    asleep = static_cast<float>(quietSamples) > 0.25f * sampleRate;
}

void CliffEcho::prepare(float sampleRateToUse)
{
    constexpr auto seconds = std::array {0.131f, 0.172f};

    sampleRate = sampleRateToUse;

    for (auto side = 0u; side < 2; ++side)
    {
        lengths[side] = static_cast<int>(seconds[side] * sampleRate);
        delays[side].setMaximum(lengths[side]);
        highCut[side].reset();
        highCut[side].setCutoff(1700.f, sampleRate);
        lowCut[side].reset();
        lowCut[side].setCutoff(180.f, sampleRate);
    }

    choker.reset();
    quietSamples = 0;
    asleep = true;
}

void CliffEcho::process(Mix& mix, int numSamples) noexcept
{
    constexpr auto silence = 2e-6f;
    constexpr auto feedback = 0.24f;

    auto gain = choker.current();
    auto end = choker.advance(numSamples, sampleRate);
    auto step = (end - gain) / static_cast<float>(numSamples);

    if (peakOf(mix.echo.data(), numSamples) > silence)
        asleep = false;

    if (asleep)
        return;

    auto peak = 0.f;

    for (auto i = 0u; i < static_cast<std::size_t>(numSamples); ++i)
    {
        gain += step;

        auto left = delays[0].read(lengths[0]);
        auto right = delays[1].read(lengths[1]);
        peak = std::max({peak, std::abs(left), std::abs(right)});

        auto filtered = [&](std::size_t side, float input)
        { return lowCut[side].high(highCut[side].low(input)); };

        delays[0].write(filtered(0, mix.echo[i] + feedback * right));
        delays[1].write(filtered(1, mix.echo[i] + feedback * left));

        left *= gain;
        right *= gain;
        mix.left[i] += left;
        mix.right[i] += right;
        mix.reverbLeft[i] += 0.4f * left;
        mix.reverbRight[i] += 0.4f * right;
    }

    quietSamples = peak < silence ? quietSamples + numSamples : 0;
    asleep = static_cast<float>(quietSamples) > 0.25f * sampleRate;
}

void Limiter::prepare(float sampleRate) noexcept
{
    for (auto& filter: rumble)
    {
        filter.reset();
        filter.setCutoff(22.f, sampleRate);
    }

    attack = approachFactor(0.0006f, sampleRate, 1.f);
    release = approachFactor(0.14f, sampleRate, 1.f);
    reduction = 1.f;
}

void Limiter::process(float* left, float* right, int numSamples) noexcept
{
    constexpr auto threshold = 0.72f;
    constexpr auto room = ceiling - threshold;

    auto soften = [](float value)
    {
        auto size = std::abs(value);

        if (size <= threshold)
            return value;

        auto shaped = threshold + room * std::tanh((size - threshold) / room);
        return std::copysign(shaped, value);
    };

    lowest = reduction;

    for (auto n = 0; n < numSamples; ++n)
    {
        auto l = rumble[0].high(left[n]);
        auto r = rumble[1].high(right[n]);
        auto peak = std::max(std::abs(l), std::abs(r));
        auto wanted = peak > threshold ? threshold / peak : 1.f;

        reduction += (wanted < reduction ? attack : release) * (wanted - reduction);
        lowest = std::min(lowest, reduction);
        left[n] = soften(l * reduction);
        right[n] = soften(r * reduction);
    }
}
} // namespace Litho::Audio
