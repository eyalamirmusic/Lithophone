#include <litho_Music/Sustained.h>

namespace Litho::Music
{
namespace
{
float slowSine(double seconds, double period, double offset = 0.0)
{
    auto turns = seconds / period + offset;
    return sineTurns((float) (turns - std::floor(turns)));
}

template <std::size_t count>
void resetAll(std::array<Svf, count>& filters)
{
    for (auto& filter: filters)
        filter.reset();
}
} // namespace

void Drone::reset()
{
    for (auto i = std::size_t {0}; i < oscillatorCount; ++i)
    {
        phases[i] = (float) i * 0.381966f - std::floor((float) i * 0.381966f);
        gains[i].set(0.f);
    }

    resetAll(filters);
    level.set(0.f);
    seconds = 0.0;
}

void Drone::render(const Controls& controls, StereoBlock& out)
{
    struct Oscillator
    {
        float hz;
        float pan;
        float level;
        double period;
    };

    static constexpr auto oscillators = std::array<Oscillator, oscillatorCount> {{
        {73.33f, -0.55f, 0.55f, 17.0},
        {73.52f, 0.55f, 0.55f, 17.0},
        {109.83f, 0.7f, 0.42f, 23.0},
        {110.16f, -0.7f, 0.42f, 23.0},
        {146.62f, -0.85f, 0.6f, 13.0},
        {147.05f, 0.85f, 0.6f, 13.0},
        {54.98f, 0.1f, 0.18f, 31.0},
        {220.35f, -0.2f, 0.5f, 19.0},
    }};

    seconds += timing.blockSeconds;

    auto breath =
        0.5f + 0.32f * slowSine(seconds, 11.3) + 0.18f * slowSine(seconds, 7.1);
    auto cutoff = 240.f + 460.f * breath * breath + 260.f * controls.dawn;
    auto drift = 18.f * slowSine(seconds, 9.7, 0.3);

    filters[0].set(cutoff + drift, 0.62f, timing.sampleRate);
    filters[1].set(cutoff + drift, 0.9f, timing.sampleRate);
    filters[2].set(cutoff - drift, 0.62f, timing.sampleRate);
    filters[3].set(cutoff - drift, 0.9f, timing.sampleRate);

    auto block = StereoBlock {};

    for (auto i = std::size_t {0}; i < oscillatorCount; ++i)
    {
        const auto& oscillator = oscillators[i];
        auto swing =
            0.72f + 0.28f * slowSine(seconds, oscillator.period, 0.17 * (double) i);
        gains[i].aim(oscillator.level * swing, timing.glide(0.8f));

        auto pan = Pan::at(oscillator.pan);
        auto increment = oscillator.hz / timing.sampleRate;

        for (auto n = 0; n < blockSize; ++n)
        {
            auto value = blepSaw(phases[i], increment) * gains[i].next();
            phases[i] = wrapPhase(phases[i] + increment);
            block.add(n, value * pan.left, value * pan.right);
        }
    }

    auto loudness =
        0.062f * (0.8f + 0.35f * breath) * (1.f - 0.25f * controls.harmony);
    level.aim(loudness, timing.glide(0.4f));

    for (auto n = std::size_t {0}; n < blockSize; ++n)
    {
        auto gain = level.next();
        auto left = filters[1].low(filters[0].low(block.left[n]));
        auto right = filters[3].low(filters[2].low(block.right[n]));
        out.add((int) n, left * gain, right * gain);
    }
}

void Lean::reset()
{
    for (auto& voice: voices)
        voice = {};
}

void Lean::strike(int stone)
{
    if (stone >= 0 && stone < (int) voices.size())
        voices[(std::size_t) stone].drive = 1.f;
}

void Lean::render(const Controls& controls, StereoBlock& out)
{
    auto fade = std::exp(-timing.blockSeconds / 2.6f);

    for (auto i = std::size_t {0}; i < voices.size(); ++i)
    {
        auto& voice = voices[i];
        voice.drive *= fade;

        if (voice.drive < 1.0e-4f && voice.gain.value < 1.0e-5f)
        {
            voice.drive = 0.f;
            voice.gain.set(0.f);
            continue;
        }

        auto target = 0.02f * voice.drive * (1.f - 0.6f * controls.calling);
        voice.gain.aim(target, timing.glide(0.35f));

        auto hz = degreeToHz(firstStoneDegree - degreesPerOctave + (int) i);
        auto low = hz / timing.sampleRate;
        auto left = hz * 1.998f / timing.sampleRate;
        auto right = hz * 2.003f / timing.sampleRate;

        for (auto n = 0; n < blockSize; ++n)
        {
            auto gain = voice.gain.next();
            auto body = sineTurns(voice.phases[0]);
            out.add(n,
                    gain * (body + 0.6f * sineTurns(voice.phases[1])),
                    gain * (body + 0.6f * sineTurns(voice.phases[2])));

            voice.phases[0] = wrapPhase(voice.phases[0] + low);
            voice.phases[1] = wrapPhase(voice.phases[1] + left);
            voice.phases[2] = wrapPhase(voice.phases[2] + right);
        }
    }
}

void Pad::reset()
{
    banks = {};
    auto seedPhase = 0.f;

    for (auto& bank: banks)
        for (auto& note: bank.notes)
            for (auto& phase: note.phases)
            {
                seedPhase += 0.618034f;
                phase = seedPhase - std::floor(seedPhase);
            }

    resetAll(filters);
    current = 0;
    playing = false;
    seconds = 0.0;
}

void Pad::play(const Chord& chord)
{
    current = 1 - current;
    playing = true;

    for (auto i = std::size_t {0}; i < chord.padDegrees.size(); ++i)
        banks[current].notes[i].hz = degreeToHz(chord.padDegrees[i]);
}

void Pad::render(const Controls& controls, StereoBlock& out)
{
    static constexpr auto detune = std::array {0.9968f, 1.0004f, 1.0035f};
    static constexpr auto spread = std::array {-0.85f, 0.05f, 0.85f};
    static constexpr auto notePans = std::array {-0.15f, 0.25f, -0.3f, 0.3f};

    seconds += timing.blockSeconds;

    if (!playing || controls.harmony < 1.0e-4f)
        return;

    auto block = StereoBlock {};

    for (auto b = std::size_t {0}; b < banks.size(); ++b)
    {
        auto& bank = banks[b];
        auto sounding = b == current;
        bank.gain.aim(sounding ? 1.f : 0.f, timing.glide(sounding ? 1.3f : 0.85f));

        for (auto i = std::size_t {0}; i < bank.notes.size(); ++i)
        {
            auto& note = bank.notes[i];

            for (auto o = std::size_t {0}; o < oscillatorsPerNote; ++o)
            {
                auto pan = Pan::at(spread[o] + notePans[i] * 0.4f);
                auto increment = note.hz * detune[o] / timing.sampleRate;
                auto phase = note.phases[o];
                auto gain = bank.gain;

                for (auto n = 0; n < blockSize; ++n)
                {
                    auto value = blepSaw(phase, increment) * gain.next();
                    phase = wrapPhase(phase + increment);
                    block.add(n, value * pan.left, value * pan.right);
                }

                note.phases[o] = phase;
            }
        }

        for (auto n = 0; n < blockSize; ++n)
            bank.gain.next();
    }

    auto sweep = 0.5f + 0.5f * slowSine(seconds, 14.9);
    auto cutoff = 520.f + 420.f * sweep + (900.f + 1500.f * sweep) * controls.bloom;
    cutoff *= 1.f - 0.4f * controls.calling;

    for (auto& filter: filters)
        filter.set(cutoff, 0.7f, timing.sampleRate);

    auto level = 0.03f * controls.harmony * (1.f + 0.75f * controls.bloom);

    for (auto n = std::size_t {0}; n < blockSize; ++n)
    {
        auto left = filters[1].low(filters[0].low(block.left[n]));
        auto right = filters[3].low(filters[2].low(block.right[n]));
        out.add((int) n, left * level, right * level);
    }
}

void Bass::reset()
{
    target = hz = lowestD;
    drive = 0.f;
    phase = 0.f;
    gain.set(0.f);
}

void Bass::play(float newHz, float velocity)
{
    target = newHz;
    drive = velocity;
}

void Bass::render(const Controls& controls, StereoBlock& out)
{
    drive *= std::exp(-timing.blockSeconds / 3.2f);
    hz += (target - hz) * timing.glide(0.035f);
    gain.aim(drive * controls.harmony * mix(0.075f, 0.12f, controls.bloom),
             timing.glide(0.06f));

    if (drive < 1.0e-4f && gain.value < 1.0e-6f)
        return;

    auto increment = hz / timing.sampleRate;

    for (auto n = 0; n < blockSize; ++n)
    {
        auto value = sineTurns(phase) + 0.32f * sineTurns(2.f * phase)
                     + 0.12f * sineTurns(3.f * phase);
        phase = wrapPhase(phase + increment);
        value *= gain.next();
        out.add(n, value, value);
    }
}

void Shimmer::reset(Rng& rng)
{
    chord = &chords[0];

    for (auto& voice: voices)
    {
        voice.phase = rng.unit();
        voice.twinPhase = rng.unit();
        voice.gain.set(0.f);
        voice.drift.reset(rng, rng.range(0.35f, 0.9f));
    }
}

void Shimmer::render(const Controls& controls, Rng& rng, StereoBlock& out)
{
    static constexpr auto lowestDegree = 15;

    for (auto i = std::size_t {0}; i < voices.size(); ++i)
    {
        auto& voice = voices[i];
        auto degree = lowestDegree + (int) i;
        auto flicker = voice.drift.advance(rng, timing.blockSeconds);
        auto weight = chord->contains(degree) ? 1.f : 0.12f;
        auto tilt = 1.f / (1.f + 0.12f * (float) i);
        auto target = 0.02f * weight * tilt * flicker * flicker * controls.bloom
                      * (1.f - 0.7f * controls.calling);
        voice.gain.aim(target, timing.glide(0.5f));

        if (target < 1.0e-7f && voice.gain.value < 1.0e-7f)
            continue;

        auto hz = degreeToHz(degree);
        auto pan = Pan::at((i % 2 == 0 ? -1.f : 1.f) * (0.3f + 0.065f * (float) i));
        auto increment = hz * 0.9991f / timing.sampleRate;
        auto twin = hz * 1.0011f / timing.sampleRate;

        for (auto n = 0; n < blockSize; ++n)
        {
            auto gain = voice.gain.next();
            auto one = gain * sineTurns(voice.phase);
            auto two = gain * sineTurns(voice.twinPhase);
            voice.phase = wrapPhase(voice.phase + increment);
            voice.twinPhase = wrapPhase(voice.twinPhase + twin);
            out.add(n,
                    one * pan.left + two * pan.right,
                    one * pan.right + two * pan.left);
        }
    }
}

void Swell::reset()
{
    rising = false;
    riseStrength = riseProgress = 0.f;
    resetAll(filters);
    airGain.set(0.f);
    toneGain.set(0.f);
    boomDrive = boomPitch = boomPhase = 0.f;
    boomGain.set(0.f);
}

void Swell::rise(float strength, float newSeconds)
{
    riseStrength = rising ? std::max(riseStrength, strength) : strength;
    riseProgress = rising ? riseProgress : 0.f;
    riseSeconds = std::max(0.1f, newSeconds);
    rising = true;
}

void Swell::land(float strength)
{
    rising = false;
    boomDrive = strength;
    boomPitch = 1.f;
    boomDecay = mix(1.1f, 2.6f, strength);
}

void Swell::render(Rng& rng, StereoBlock& out)
{
    if (rising)
        riseProgress =
            std::min(1.f, riseProgress + timing.blockSeconds / riseSeconds);

    auto shape = rising ? riseProgress * riseProgress * riseStrength : 0.f;
    auto glide = timing.glide(rising ? 0.05f : 0.45f);
    airGain.aim(0.11f * shape, glide);
    toneGain.aim(0.03f * shape, glide);

    if (rising || airGain.value > 1.0e-6f)
    {
        auto centre = 300.f * std::exp2(3.4f * riseProgress);
        filters[0].set(centre, 1.1f, timing.sampleRate);
        filters[1].set(centre * 1.06f, 1.1f, timing.sampleRate);

        auto increments = std::array {degreeToHz(10) / timing.sampleRate,
                                      degreeToHz(13) * 1.001f / timing.sampleRate,
                                      degreeToHz(15) * 0.999f / timing.sampleRate};

        for (auto n = 0; n < blockSize; ++n)
        {
            auto air = airGain.next();
            auto tone = toneGain.next();
            auto root = sineTurns(tonePhases[0]);
            auto fifth = sineTurns(tonePhases[1]);
            auto octave = sineTurns(tonePhases[2]);

            for (auto i = std::size_t {0}; i < tonePhases.size(); ++i)
                tonePhases[i] = wrapPhase(tonePhases[i] + increments[i]);

            out.add(n,
                    air * filters[0].band(rng.bipolar()) + tone * (root + fifth),
                    air * filters[1].band(rng.bipolar()) + tone * (root + octave));
        }
    }

    boomDrive *= std::exp(-timing.blockSeconds / boomDecay);
    boomPitch *= std::exp(-timing.blockSeconds / 0.11f);
    boomGain.aim(0.16f * boomDrive, timing.glide(0.018f));

    if (boomGain.value < 1.0e-6f && boomDrive < 1.0e-5f)
        return;

    auto increment = lowestD * 0.5f * (1.f + 1.3f * boomPitch) / timing.sampleRate;

    for (auto n = 0; n < blockSize; ++n)
    {
        auto value = 0.8f * sineTurns(boomPhase) + 0.45f * sineTurns(2.f * boomPhase)
                     + 0.12f * sineTurns(3.f * boomPhase);
        boomPhase = wrapPhase(boomPhase + increment);
        value *= boomGain.next();
        out.add(n, value, value);
    }
}
} // namespace Litho::Music
