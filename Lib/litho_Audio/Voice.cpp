#include "Voice.h"

namespace Litho::Audio
{
namespace
{
int toSamples(float seconds, float sampleRate) noexcept
{
    return static_cast<int>(std::lround(seconds * sampleRate));
}

// Keeps filtered noise equally loud at any centre frequency and sample rate.
float noiseLevel(const Layer& layer, float hertz, float sampleRate) noexcept
{
    if (layer.shape == FilterShape::High)
        return 1.f;

    auto bandwidth = hertz * (layer.shape == FilterShape::Band ? 1.57f / layer.q : 1.1f);
    return std::min(std::sqrt(0.5f * sampleRate / bandwidth), 24.f);
}
} // namespace

int Voice::lifeOf(const VoiceSpec& voice) const noexcept
{
    auto seconds = voice.grains.span + 0.05f;

    for (auto& mode: voice.modes)
        if (mode.gain != 0.f)
            seconds = std::max(seconds, mode.t60 * 1.5f + voice.grains.span);

    for (auto& layer: voice.layers)
        if (layer.kind != LayerKind::Off)
            seconds =
                std::max(seconds, layer.delay + layer.attack + layer.t60 * 1.5f);

    return toSamples(seconds, sampleRate) + chunkSize;
}

void Voice::start(const VoiceSpec& specToUse, std::uint32_t seed, float rate) noexcept
{
    spec = specToUse;
    sampleRate = rate;
    random = Random {seed};

    bank.clear();
    bank.setModes(spec.modes, sampleRate);
    exciter.start(spec.contact, sampleRate);
    spatializer.reset();

    for (auto i = 0u; i < layers.size(); ++i)
    {
        layers[i].filter.reset();
        layers[i].phase = 0.f;
        layers[i].decay = decayFactor(spec.layers[i].t60, sampleRate);
    }

    grainGate = 0.f;
    grainGateFactor = decayFactor(0.011f, sampleRate);
    nextGrain = 0.f;
    age = 0;
    waiting = toSamples(spec.delay, sampleRate);
    remaining = lifeOf(spec);
    level = spec.gain * 0.3f;
}

void Voice::restrike(const VoiceSpec& again) noexcept
{
    // The voice keeps its own gain, so the contact carries the difference.
    auto contact = again.contact;
    auto change = again.gain / std::max(spec.gain, 1e-4f);
    contact.strength *= change;
    contact.noise *= change;

    spec.position = again.position;
    exciter.start(contact, sampleRate);
    remaining = lifeOf(spec);
}

void Voice::addGrains(int numSamples, Chunk& gate) noexcept
{
    auto& grains = spec.grains;
    auto span = grains.span * sampleRate;

    for (auto n = 0; n < numSamples; ++n)
    {
        auto left = 1.f - static_cast<float>(age + n) / span;
        nextGrain -= 1.f;

        if (left > 0.f && nextGrain <= 0.f)
        {
            auto size = random.unit();
            size = (0.25f + 0.75f * size * size) * std::sqrt(left);
            bank.kick(random.below(VoiceSpec::numModes),
                      std::copysign(size * grains.level, random.bipolar()));
            grainGate = std::max(grainGate, size);

            auto wait = -std::log(std::max(random.unit(), 1e-4f));
            nextGrain = wait * sampleRate / (grains.perSecond * (0.25f + left));
        }

        gate[static_cast<std::size_t>(n)] = grainGate;
        grainGate *= grainGateFactor;
    }
}

void Voice::addLayer(int index,
                     const Chunk* gate,
                     Chunk& output,
                     int numSamples) noexcept
{
    auto slot = static_cast<std::size_t>(index);
    auto& layer = spec.layers[slot];
    auto& state = layers[slot];
    auto offset = static_cast<float>(age) - layer.delay * sampleRate;

    if (layer.kind == LayerKind::Off
        || offset + static_cast<float>(numSamples) <= 0.f)
        return;

    auto seconds = std::max(offset, 0.f) / sampleRate;
    auto progress = 1.f - std::exp(-3.f * seconds / layer.sweep);
    auto hertz = layer.from * std::pow(layer.to / layer.from, progress);
    auto attackStep = 1.f / std::max(layer.attack * sampleRate, 1.f);
    auto attackSamples = layer.attack * sampleRate;
    auto envelope = std::pow(state.decay, std::max(offset - attackSamples, 0.f));
    auto gain = layer.gain;
    auto phaseStep = hertz / sampleRate;

    if (layer.kind == LayerKind::Noise)
    {
        state.filter.set(hertz, layer.q, sampleRate);
        gain *= noiseLevel(layer, hertz, sampleRate);
    }

    for (auto n = 0; n < numSamples; ++n)
    {
        auto time = offset + static_cast<float>(n);

        if (time < 0.f)
            continue;

        auto rise = std::min(time * attackStep, 1.f);
        rise = rise * rise * (3.f - 2.f * rise);

        if (time > attackSamples)
            envelope *= state.decay;

        auto i = static_cast<std::size_t>(n);
        auto amount = gain * rise * envelope * (gate != nullptr ? (*gate)[i] : 1.f);

        if (layer.kind == LayerKind::Sine)
        {
            output[i] += amount * std::sin(twoPi * state.phase);
            state.phase += phaseStep;
            state.phase -= std::floor(state.phase);
        }
        else
        {
            output[i] += amount * state.filter.process(random.bipolar(), layer.shape);
        }
    }
}

void Voice::render(const Listener& listener, int numSamples, Mix& mix) noexcept
{
    if (!isActive())
        return;

    if (waiting > 0)
    {
        waiting -= numSamples;
        return;
    }

    auto excitation = Chunk {};
    auto output = Chunk {};
    auto gate = Chunk {};
    auto grainy = spec.grains.perSecond > 0.f;

    exciter.addTo(excitation.data(), numSamples, random);

    if (grainy)
        addGrains(numSamples, gate);

    bank.process(excitation.data(), output.data(), numSamples, 1.f);

    for (auto i = 0; i < VoiceSpec::numLayers; ++i)
        addLayer(i, grainy && i == 0 ? &gate : nullptr, output, numSamples);

    auto energy = 0.f;

    for (auto& sample: output)
    {
        sample *= spec.gain;
        energy += sample * sample;
    }

    auto placement = spec.onStage ? spec.stage : place(listener, spec.position);
    spatializer.process(
        output.data(), nullptr, numSamples, placement, 0.f, sampleRate, mix);

    auto now = std::sqrt(energy / static_cast<float>(numSamples))
               * std::max(placement.left, placement.right);
    level += 0.3f * (now - level);
    age += numSamples;
    remaining -= numSamples;
}

void StoneVoice::prepare(const StoneTuning& tuningToUse,
                         float rate,
                         std::uint32_t seed) noexcept
{
    tuning = tuningToUse;
    sampleRate = rate;
    random = Random {seed};

    auto size = std::clamp(tuning.size, 0.f, 1.f);
    auto pitch = tuning.frequency;
    auto ring = 4.1f + 2.1f * size;

    // Ratio, gain and share of the full ring. The upper partials follow a free stone
    // bar, bent a little by its irregular cut.
    struct Partial
    {
        float ratio, gain, ring;
    };

    auto bodyPartials = std::array<Partial, 16> {{
        {1.f, 1.f, 1.f},
        {0.5f, 0.12f + 0.34f * size, 0.62f},
        {2.003f, 0.2f, 0.7f},
        {2.756f, 0.42f, 0.46f},
        {4.07f, 0.16f, 0.32f},
        {5.404f, 0.34f, 0.21f},
        {6.79f, 0.16f, 0.14f},
        {8.933f, 0.3f, 0.09f},
        {11.21f, 0.18f, 0.06f},
        {13.34f, 0.22f, 0.045f},
        {17.1f, 0.16f, 0.03f},
        {1.51f, 0.05f, 0.3f},
    }};

    // Signs cancel at the strike, so the image starts in the middle and then opens.
    auto shimmerPartials = std::array<Partial, 8> {{
        {1.0021f, 0.24f, 1.04f},
        {0.9982f, -0.24f, 0.96f},
        {2.0095f, 0.12f, 0.72f},
        {2.7665f, -0.2f, 0.48f},
        {4.0905f, 0.12f, 0.3f},
        {5.4265f, -0.16f, 0.2f},
        {8.968f, 0.14f, 0.085f},
        {13.39f, 0.1f, 0.04f},
    }};

    // Each stone is its own rock: the upper partials land a little differently.
    auto character = Random {seed ^ 0x51ed27u};

    auto toModes = [&]<std::size_t Count>(const std::array<Partial, Count>& source)
    {
        auto modes = std::array<Mode, Count> {};

        for (auto i = std::size_t {0}; i < Count; ++i)
        {
            auto& partial = source[i];
            auto bend = partial.ratio > 2.5f ? character.vary(0.006f) : 1.f;
            modes[i] = {
                pitch * partial.ratio * bend, ring * partial.ring, partial.gain};
        }

        return modes;
    };

    body.clear();
    body.setModes(toModes(bodyPartials), sampleRate);
    shimmer.clear();
    shimmer.setModes(toModes(shimmerPartials), sampleRate);

    constexpr auto songRatios =
        std::array {1.f, 1.0032f, 2.001f, 1.9945f, 3.0025f, 0.5f};

    for (auto i = 0u; i < partials.size(); ++i)
    {
        partials[i].setFrequency(pitch * songRatios[i], sampleRate);
        partials[i].setPhase(character.unit());
    }

    song.reset();
    song.setTimes(0.085f, 3.4f, sampleRate);

    for (auto i = 0u; i < breath.size(); ++i)
    {
        breath[i].reset();
        breath[i].set(pitch * (i == 0 ? 2.f : 4.f), i == 0 ? 14.f : 7.f, sampleRate);
    }

    for (auto& exciter: exciters)
        exciter.stop();

    spatializer.reset();
    nextExciter = 0;
    level = 0.f;
    hushing = 0;
    awake = false;
}

void StoneVoice::strike(float velocity, const Vec3& positionToUse) noexcept
{
    auto force = std::clamp(velocity, 0.f, 1.f);
    auto contact = Contact {};
    contact.strength = 0.05f + 0.95f * std::pow(force, 1.4f);
    contact.width = 0.0024f - 0.0018f * std::sqrt(force);
    contact.noise = (0.004f + 0.32f * force * force) * random.vary(0.15f);
    contact.noiseSeconds = 0.004f + 0.005f * force;

    exciters[static_cast<std::size_t>(nextExciter)].start(contact, sampleRate);
    nextExciter = (nextExciter + 1) % static_cast<int>(exciters.size());
    position = positionToUse;
    hushing = 0;
    awake = true;
}

void StoneVoice::sing(float loudness, const Vec3& positionToUse) noexcept
{
    song.trigger(std::clamp(loudness, 0.f, 1.f));
    position = positionToUse;
    hushing = 0;
    awake = true;
}

void StoneVoice::hush() noexcept
{
    if (!awake)
        return;

    hushing = toSamples(0.5f, sampleRate);

    for (auto& exciter: exciters)
        exciter.stop();
}

void StoneVoice::renderSong(int numSamples,
                            Chunk& mono,
                            Chunk& side,
                            Chunk& drive) noexcept
{
    if (song.isSilent())
        return;

    // A little of the song leaks into the stone, which rings on after it.
    auto leak = 0.35f / sampleRate;
    auto air = std::sqrt(sampleRate / 48000.f);

    for (auto n = 0u; n < static_cast<std::size_t>(numSamples); ++n)
    {
        auto swell = 1.5f * song.next();
        auto shine = swell * std::sqrt(std::max(swell, 0.f));
        auto noise = random.bipolar() * air;

        auto main = partials[0].next();
        auto pair = partials[1].next();
        auto octave = partials[2].next();
        auto octavePair = partials[3].next();
        auto twelfth = partials[4].next();
        auto deep = partials[5].next();
        auto halo = breath[0].process(noise, FilterShape::Band);
        auto hiss = breath[1].process(noise, FilterShape::Band);

        mono[n] += swell * (0.62f * main + 0.1f * tuning.size * deep + 0.9f * halo)
                   + shine * (0.17f * octave + 0.07f * twelfth + 0.3f * hiss);
        side[n] += swell * 0.2f * pair + shine * (0.12f * octavePair + 0.14f * hiss);
        drive[n] += swell * leak * (main + 40.f * noise);
    }

    for (auto& partial: partials)
        partial.normalize();
}

void StoneVoice::render(const Listener& listener, int numSamples, Mix& mix) noexcept
{
    if (!awake)
        return;

    // What a full-velocity strike leaves ringing after its contact.
    constexpr auto fullRing = 1.f;
    constexpr auto gain = 0.3f;

    auto excitation = Chunk {};
    auto mono = Chunk {};
    auto side = Chunk {};
    auto damping = 1.f;

    if (hushing > 0)
    {
        damping = decayFactor(0.2f, sampleRate);
        song.scale(std::pow(damping, static_cast<float>(numSamples)));
        hushing -= numSamples;
    }

    for (auto& exciter: exciters)
        if (exciter.isActive())
            exciter.addTo(excitation.data(), numSamples, random);

    renderSong(numSamples, mono, side, excitation);
    body.process(excitation.data(), mono.data(), numSamples, damping);
    shimmer.process(excitation.data(), side.data(), numSamples, damping);

    for (auto n = 0u; n < static_cast<std::size_t>(numSamples); ++n)
    {
        mono[n] *= gain;
        side[n] *= gain;
    }

    // A called note has to be readable from across the bowl; a struck one is close.
    auto calling = std::min(song.current() * 5.f, 1.f);

    spatializer.process(mono.data(),
                        side.data(),
                        numSamples,
                        place(listener, position, 0.16f + 0.42f * calling),
                        1.f,
                        sampleRate,
                        mix);

    auto amplitude = body.amplitude() + 0.7f * song.current();
    level = std::min(amplitude / fullRing, 1.f);

    auto struck = false;

    for (auto& exciter: exciters)
        struck = struck || exciter.isActive();

    if (!struck && song.isSilent() && amplitude < 2e-5f)
    {
        body.clear();
        shimmer.clear();
        spatializer.reset();
        level = 0.f;
        awake = false;
    }
}

void HeartVoice::prepare(float frequency,
                         const Vec3& positionToUse,
                         float rate,
                         std::uint32_t seed) noexcept
{
    sampleRate = rate;
    position = positionToUse;
    random = Random {seed};

    struct Tone
    {
        float ratio, gain;
    };

    // The root, its fifth, the octave, the major third above it and the sub-octave.
    constexpr auto chord = std::array<Tone, 5> {
        {{1.f, 1.f}, {1.5f, 0.42f}, {2.f, 0.36f}, {2.5198f, 0.2f}, {0.5f, 0.34f}}};
    constexpr auto harmonics = std::array<Tone, 2> {{{1.f, 1.f}, {2.f, 0.3f}}};

    auto index = 0u;

    for (auto& tone: chord)
    {
        for (auto& harmonic: harmonics)
        {
            auto pitch = frequency * tone.ratio * harmonic.ratio;
            auto gain = tone.gain * harmonic.gain;
            auto bright = harmonic.ratio > 1.f || tone.ratio > 2.f;

            for (auto detune: {-0.4f, 0.55f})
            {
                auto& partial = partials[index++];
                partial.rotator.setFrequency(pitch + detune * random.range(0.6f, 1.f),
                                             sampleRate);
                partial.rotator.setPhase(random.unit());
                partial.gain = gain * (detune < 0.f ? 0.62f : 0.4f);
                partial.side = partial.gain * (detune < 0.f ? -0.3f : 0.45f);
                partial.bright = bright;
            }
        }
    }

    breath[0].reset();
    breath[0].set(frequency * 4.f, 5.f, sampleRate);
    breath[1].reset();
    breath[1].set(frequency * 7.5f, 4.f, sampleRate);
    swell.reset();
    swell.setTimes(0.16f, 7.f, sampleRate);
    spatializer.reset();
    awake = false;
}

void HeartVoice::sing(float level) noexcept
{
    swell.trigger(std::clamp(level, 0.f, 1.f));
    awake = true;
}

float HeartVoice::envelope() const noexcept
{
    return std::min(swell.current() * 1.15f, 1.f);
}

void HeartVoice::render(const Listener& listener, int numSamples, Mix& mix) noexcept
{
    if (!awake)
        return;

    constexpr auto gain = 0.4f;

    auto mono = Chunk {};
    auto side = Chunk {};
    auto soft = Chunk {};
    auto bright = Chunk {};

    auto air = std::sqrt(sampleRate / 48000.f);

    for (auto n = 0u; n < static_cast<std::size_t>(numSamples); ++n)
    {
        auto value = swell.next();
        soft[n] = value * gain;
        bright[n] = value * std::sqrt(std::max(value, 0.f)) * gain;

        auto noise = random.bipolar() * air;
        mono[n] = bright[n]
                  * (0.55f * breath[0].process(noise, FilterShape::Band)
                     + 0.3f * breath[1].process(noise, FilterShape::Band));
    }

    for (auto& partial: partials)
    {
        auto& envelope = partial.bright ? bright : soft;

        for (auto n = 0u; n < static_cast<std::size_t>(numSamples); ++n)
        {
            auto value = partial.rotator.next() * envelope[n];
            mono[n] += value * partial.gain;
            side[n] += value * partial.side;
        }

        partial.rotator.normalize();
    }

    // The Heart fills the bowl, so distance takes less from it than from a stone.
    auto placement = place(listener, position, 0.62f);
    placement.reverb = std::max(placement.reverb, 0.45f);

    spatializer.process(
        mono.data(), side.data(), numSamples, placement, 0.35f, sampleRate, mix);

    if (swell.isSilent())
    {
        swell.reset();
        spatializer.reset();
        awake = false;
    }
}

void WadingVoice::prepare(float rate, std::uint32_t seed) noexcept
{
    sampleRate = rate;
    random = Random {seed};
    slosh.reset();
    wash.reset();
    spatializer.reset();
    wanted = flow = 0.f;
    held = 0;
    bubblePhase = bubbleStep = bubbleLevel = 0.f;
    bubbleDecay = decayFactor(0.075f, sampleRate);
    beginSurge();
}

void WadingVoice::push(float speed, const Vec3& positionToUse) noexcept
{
    if (flow <= 0.f)
        spatializer.reset();

    wanted = std::clamp(speed, 0.f, 1.f);
    position = positionToUse;
    held = toSamples(0.2f, sampleRate);
}

// About as often as a leg comes forward.
void WadingVoice::beginSurge() noexcept
{
    surge = 0.f;
    surgeStep = (1.3f + 2.2f * flow) * random.range(0.8f, 1.25f) / sampleRate;
    surgeHeight = random.range(0.6f, 1.f);

    if (random.unit() < 0.25f + 0.45f * flow)
    {
        bubblePhase = 0.f;
        bubbleStep = random.range(260.f, 620.f) / sampleRate;
        bubbleLevel = random.range(0.3f, 1.f);
    }
}

float WadingVoice::nextBubble() noexcept
{
    if (bubbleLevel < 1e-4f)
        return 0.f;

    // Its pitch climbs as it closes.
    bubbleStep *= 1.f + 6.f / sampleRate;
    bubblePhase += bubbleStep;
    bubblePhase -= std::floor(bubblePhase);
    bubbleLevel *= bubbleDecay;
    return bubbleLevel * std::sin(twoPi * bubblePhase);
}

void WadingVoice::render(const Listener& listener, int numSamples, Mix& mix) noexcept
{
    held -= numSamples;

    if (held <= 0)
    {
        held = 0;
        wanted = 0.f;
    }

    if (wanted <= 0.f && flow < 1e-4f)
    {
        flow = 0.f;
        return;
    }

    auto step = static_cast<float>(numSamples);
    auto before = flow;
    flow += approachFactor(wanted > flow ? 0.09f : 0.24f, sampleRate, step)
            * (wanted - flow);

    auto low = 300.f + 260.f * flow;
    auto high = 1300.f + 1500.f * flow;
    slosh.set(low, 0.9f, sampleRate);
    wash.set(high, 0.8f, sampleRate);

    // Equally loud whatever the band and the sample rate.
    auto lowGain = 0.05f * std::sqrt(0.3f * sampleRate / low);
    auto highGain = 0.023f * std::sqrt(0.25f * sampleRate / high);
    auto mono = Chunk {};

    for (auto n = 0; n < numSamples; ++n)
    {
        surge += surgeStep;

        if (surge >= 1.f)
            beginSurge();

        auto wave = std::sin(0.5f * twoPi * surge);
        auto push = 0.3f + 0.7f * surgeHeight * wave * wave;
        auto along = static_cast<float>(n) / step;
        auto level = before + along * (flow - before);
        auto noise = random.bipolar();

        mono[static_cast<std::size_t>(n)] =
            level
            * (push * lowGain * slosh.process(noise, FilterShape::Band)
               + push * push * highGain * wash.process(noise, FilterShape::Band)
               + 0.03f * nextBubble());
    }

    spatializer.process(mono.data(),
                        nullptr,
                        numSamples,
                        place(listener, position),
                        0.f,
                        sampleRate,
                        mix);
}
} // namespace Litho::Audio
