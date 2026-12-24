#include <litho_Music/Plucks.h>

namespace Litho::Music
{
namespace
{
constexpr auto lowestPluckHz = 60.f;
constexpr auto fadeSeconds = 0.1f;
} // namespace

void PluckVoice::prepare(const Timing& timing)
{
    sampleRate = timing.sampleRate;
    loop.assign((std::size_t) (sampleRate / lowestPluckHz) + 8, 0.f);
    samplesLeft = 0;
}

void PluckVoice::start(const PluckNote& note, Rng& rng)
{
    auto period = sampleRate / std::max(note.hz, lowestPluckHz);
    damping = mix(0.5f, 0.12f, clamp01(note.brightness));
    length = std::max(2, (int) std::floor(period - damping - 0.2f));

    auto fraction = period - damping - (float) length;
    allpass = (1.f - fraction) / (1.f + fraction);
    feedback = std::pow(0.001f, period / (sampleRate * note.seconds));

    auto cutoff = mix(900.f, 6500.f, clamp01(note.brightness * note.velocity));
    auto share = 1.f - std::exp(-6.2831853f * cutoff / sampleRate);
    auto first = 0.f;
    auto second = 0.f;
    auto sum = 0.f;

    for (auto i = 0; i < length; ++i)
    {
        first += (rng.bipolar() - first) * share;
        second += (first - second) * share;
        loop[(std::size_t) i] = second;
    }

    // Plucking away from the bridge notches the harmonics that have a node there.
    auto pickOffset = std::max(1, (int) ((float) length * rng.range(0.14f, 0.24f)));

    for (auto i = length - 1; i >= pickOffset; --i)
        loop[(std::size_t) i] -= 0.85f * loop[(std::size_t) (i - pickOffset)];

    for (auto i = 0; i < length; ++i)
        sum += loop[(std::size_t) i];

    auto mean = sum / (float) length;
    auto power = 0.f;

    for (auto i = 0; i < length; ++i)
    {
        loop[(std::size_t) i] -= mean;
        power += loop[(std::size_t) i] * loop[(std::size_t) i];
    }

    auto rms = std::sqrt(power / (float) length) + 1.0e-9f;
    auto scale = 0.35f * note.velocity / rms;

    for (auto i = 0; i < length; ++i)
        loop[(std::size_t) i] *= scale;

    pan = Pan::at(note.pan);
    index = 0;
    lastInput = allpassInput = allpassOutput = 0.f;
    attack = 0.f;
    attackStep = 1.f / (0.002f * sampleRate);
    samplesLeft = (int) (note.seconds * 1.1f * sampleRate);
}

void PluckVoice::render(StereoBlock& out)
{
    auto fadeStep = 1.f / (fadeSeconds * sampleRate);

    for (auto i = 0; i < blockSize && samplesLeft > 0; ++i)
    {
        auto value = loop[(std::size_t) index];
        auto damped = value + (lastInput - value) * damping;
        lastInput = value;

        allpassOutput = allpass * (damped - allpassOutput) + allpassInput;
        allpassInput = damped;
        loop[(std::size_t) index] = allpassOutput * feedback;

        if (++index == length)
            index = 0;

        attack = std::min(1.f, attack + attackStep);
        value *= attack * std::min(1.f, (float) samplesLeft * fadeStep);
        --samplesLeft;

        out.add(i, value * pan.left, value * pan.right);
    }
}

void BellVoice::start(const BellNote& note)
{
    constexpr auto ratios = std::array {1.f, 2.756f, 5.404f};
    constexpr auto decays = std::array {1.f, 0.42f, 0.16f};
    auto levels = std::array {1.f, 0.42f * note.metal, 0.3f * note.metal};

    for (auto i = std::size_t {0}; i < partials.size(); ++i)
    {
        auto turns = note.hz * ratios[i] / sampleRate;
        auto audible = turns < 0.45f;
        auto decay = std::pow(0.001f, 1.f / (note.seconds * decays[i] * sampleRate));

        partials[i].real = audible ? note.level * levels[i] : 0.f;
        partials[i].imaginary = 0.f;
        partials[i].stepReal = decay * std::cos(6.2831853f * turns);
        partials[i].stepImaginary = decay * std::sin(6.2831853f * turns);
    }

    pan = Pan::at(note.pan);
    attack = 0.f;
    attackStep = 1.f / (0.004f * sampleRate);
    samplesLeft = (int) (note.seconds * 1.1f * sampleRate);
}

void BellVoice::render(StereoBlock& out)
{
    auto fadeStep = 1.f / (fadeSeconds * sampleRate);

    for (auto i = 0; i < blockSize && samplesLeft > 0; ++i)
    {
        auto value = 0.f;

        for (auto& partial: partials)
        {
            auto real = partial.real * partial.stepReal
                        - partial.imaginary * partial.stepImaginary;
            partial.imaginary = partial.real * partial.stepImaginary
                                + partial.imaginary * partial.stepReal;
            partial.real = real;
            value += partial.imaginary;
        }

        attack = std::min(1.f, attack + attackStep);
        value *= attack * std::min(1.f, (float) samplesLeft * fadeStep);
        --samplesLeft;

        out.add(i, value * pan.left, value * pan.right);
    }
}

void PluckBody::prepare(const Timing& timing)
{
    for (auto& filter: low)
        filter.set(215.f, 1.4f, timing.sampleRate);

    for (auto& filter: high)
        filter.set(620.f, 1.1f, timing.sampleRate);
}

void PluckBody::reset()
{
    for (auto channel = std::size_t {0}; channel < 2; ++channel)
    {
        low[channel].reset();
        high[channel].reset();
    }
}

void PluckBody::process(StereoBlock& block)
{
    auto processChannel =
        [&](std::array<float, blockSize>& samples, std::size_t channel)
    {
        for (auto& sample: samples)
            sample = 0.75f * sample + 0.5f * low[channel].band(sample)
                     + 0.35f * high[channel].band(sample);
    };

    processChannel(block.left, 0);
    processChannel(block.right, 1);
}
} // namespace Litho::Music
