#include "Mixer.h"

#include <MakeASound/Realtime/ScopedNoDenormals.h>

namespace Litho::Audio
{
void LevelBoard::write(const Levels& levels) noexcept
{
    constexpr auto order = std::memory_order_relaxed;

    rms.store(levels.rms, order);
    low.store(levels.low, order);
    mid.store(levels.mid, order);
    high.store(levels.high, order);
    heart.store(levels.heart, order);
    limiterGain.store(levels.limiterGain, order);

    for (auto i = 0u; i < stones.size(); ++i)
        stones[i].store(levels.stones[i], order);
}

Levels LevelBoard::read() const noexcept
{
    constexpr auto order = std::memory_order_relaxed;

    auto levels = Levels {};
    levels.rms = rms.load(order);
    levels.low = low.load(order);
    levels.mid = mid.load(order);
    levels.high = high.load(order);
    levels.heart = heart.load(order);
    levels.limiterGain = limiterGain.load(order);

    for (auto i = 0u; i < stones.size(); ++i)
        levels.stones[i] = stones[i].load(order);

    return levels;
}

Mixer::Mixer(const Settings& settingsToUse)
    : settings(settingsToUse)
{
    masterGain.setRampTime(0.05f);
    masterGain.reset(settings.masterGain);
}

void Mixer::prepare(double sampleRateToUse, int maxBlockSize)
{
    sampleRate = static_cast<float>(sampleRateToUse);
    random = Random {settings.seed};

    auto dropped = Event {};

    while (events.pop(dropped))
    {
    }

    for (auto i = 0u; i < stones.size(); ++i)
        stones[i].prepare(settings.stones[i], sampleRate, random.bits());

    heart.prepare(
        settings.heartFrequency, settings.heartPosition, sampleRate, random.bits());
    wading.prepare(sampleRate, random.bits());

    for (auto& voice: voices)
        voice.stop();

    masterGain.setSampleRate(sampleRateToUse);
    reverb.prepare(sampleRate);
    echo.prepare(sampleRate);
    limiter.prepare(sampleRate);

    for (auto side = 0u; side < 2; ++side)
    {
        lowSplit[side].reset();
        lowSplit[side].setCutoff(220.f, sampleRate);
        highSplit[side].reset();
        highSplit[side].setCutoff(2200.f, sampleRate);
    }

    declickLeft = 0.f;
    declickRight = 0.f;
    declickFactor = decayFactor(0.012f, sampleRate);
    measured = {};
    board.write(measured);

    sourceLeft.assign(static_cast<std::size_t>(maxBlockSize), 0.f);
    sourceRight.assign(static_cast<std::size_t>(maxBlockSize), 0.f);

    if (source != nullptr)
        source->prepare(sampleRateToUse, maxBlockSize);
}

StoneVoice* Mixer::findStone(int index) noexcept
{
    if (index < 0 || index >= numStones)
        return nullptr;

    return &stones[static_cast<std::size_t>(index)];
}

void Mixer::handle(const Event& event) noexcept
{
    using Type = Event::Type;

    switch (event.type)
    {
        case Type::SetListener: listener = event.listener; break;

        case Type::SetMasterGain: masterGain.setTarget(event.amount); break;

        case Type::StrikeStone:
            if (auto* stone = findStone(event.index))
            {
                auto size =
                    settings.stones[static_cast<std::size_t>(event.index)].size;
                stone->strike(event.amount, event.position);
                play(Sounds::stoneContact(event.amount, size, random),
                     event.position);
            }
            break;

        case Type::SingStone:
            if (auto* stone = findStone(event.index))
                stone->sing(event.amount, event.position);
            break;

        case Type::HeartNote: heart.sing(event.amount); break;

        case Type::Hush:
            for (auto& stone: stones)
                stone.hush();

            reverb.choke();
            echo.choke();
            break;

        case Type::Impact: handleImpact(event); break;

        case Type::Footstep:
            play(Sounds::footstep(
                     static_cast<Surface>(event.index), event.amount, random),
                 event.position);
            break;

        case Type::Jump: play(Sounds::jump(random), event.position); break;

        case Type::Land:
            group.clear();
            Sounds::land(
                static_cast<Surface>(event.index), event.amount, random, group);

            for (auto& spec: group)
                play(spec, event.position);
            break;

        case Type::Whoosh:
            play(Sounds::whoosh(event.amount, random), event.position);
            break;

        case Type::Splash:
            group.clear();
            Sounds::splash(event.amount, random, group);

            for (auto& spec: group)
                play(spec, event.position);
            break;

        case Type::Wade: wading.push(event.amount, event.position); break;

        case Type::Cue:
            group.clear();
            Sounds::cue(static_cast<Cue>(event.index),
                        settings.stones[0].frequency,
                        random,
                        group);

            for (auto& spec: group)
                start(spec);
            break;
    }
}

void Mixer::handleImpact(const Event& event) noexcept
{
    // Resting contacts report tiny impulses; they are not worth a voice.
    if (event.amount < 0.004f)
        return;

    switch (static_cast<Body>(event.index))
    {
        case Body::Rock:
            play(Sounds::rock(event.size, event.amount, random), event.position);
            break;

        case Body::Chime:
            play(Sounds::chime(event.size,
                               event.amount,
                               settings.stones[0].frequency,
                               random),
                 event.position);
            break;

        case Body::Mallet:
            play(Sounds::mallet(event.size, event.amount, random), event.position);
            break;

        case Body::Pip:
            play(Sounds::pip(event.size, event.amount, random), event.position);
            break;
    }
}

void Mixer::play(VoiceSpec spec, const Vec3& position) noexcept
{
    spec.position = position;

    if (spec.key != 0)
    {
        for (auto& voice: voices)
        {
            if (voice.key() == spec.key)
            {
                voice.restrike(spec);
                return;
            }
        }
    }

    start(spec);
}

Voice& Mixer::findVoice() noexcept
{
    auto* quietest = &voices[0];

    for (auto& voice: voices)
    {
        if (!voice.isActive())
            return voice;

        if (voice.loudness() < quietest->loudness())
            quietest = &voice;
    }

    declickLeft += quietest->output().lastLeft();
    declickRight += quietest->output().lastRight();
    return *quietest;
}

void Mixer::start(const VoiceSpec& spec) noexcept
{
    findVoice().start(spec, random.bits(), sampleRate);
}

void Mixer::addDeclick(Mix& target, int numSamples) noexcept
{
    if (std::abs(declickLeft) + std::abs(declickRight) < 1e-6f)
        return;

    for (auto n = 0u; n < static_cast<std::size_t>(numSamples); ++n)
    {
        declickLeft *= declickFactor;
        declickRight *= declickFactor;
        target.left[n] += declickLeft;
        target.right[n] += declickRight;
    }
}

void Mixer::renderSource(float* left, float* right, int numSamples) noexcept
{
    source->render(sourceLeft.data(), sourceRight.data(), numSamples);

    for (auto n = 0; n < numSamples; ++n)
    {
        auto i = static_cast<std::size_t>(n);

        // A bad sample from outside must not poison the limiter.
        if (std::isfinite(sourceLeft[i]) && std::isfinite(sourceRight[i]))
        {
            left[n] += sourceLeft[i];
            right[n] += sourceRight[i];
        }
    }
}

void Mixer::renderChunk(float* left, float* right, int numSamples) noexcept
{
    mix.clear();

    for (auto& stone: stones)
        stone.render(listener, numSamples, mix);

    heart.render(listener, numSamples, mix);
    wading.render(listener, numSamples, mix);

    for (auto& voice: voices)
        voice.render(listener, numSamples, mix);

    addDeclick(mix, numSamples);
    echo.process(mix, numSamples);
    reverb.process(mix.reverbLeft.data(),
                   mix.reverbRight.data(),
                   mix.left.data(),
                   mix.right.data(),
                   numSamples);

    std::copy_n(mix.left.data(), numSamples, left);
    std::copy_n(mix.right.data(), numSamples, right);
}

void Mixer::measure(const float* left, const float* right, int numSamples) noexcept
{
    auto low = 0.f;
    auto mid = 0.f;
    auto high = 0.f;
    auto total = 0.f;

    auto split = [&](std::size_t side, float sample)
    {
        auto bass = lowSplit[side].low(sample);
        auto body = highSplit[side].low(sample);
        auto middle = body - bass;
        auto top = sample - body;
        low += bass * bass;
        mid += middle * middle;
        high += top * top;
        total += sample * sample;
    };

    for (auto n = 0; n < numSamples; ++n)
    {
        split(0, left[n]);
        split(1, right[n]);
    }

    auto scale = 0.5f / static_cast<float>(numSamples);
    auto step = static_cast<float>(numSamples);
    auto rise = approachFactor(0.008f, sampleRate, step);
    auto fall = approachFactor(0.16f, sampleRate, step);

    auto follow = [&](float& value, float energy)
    {
        auto now = std::sqrt(energy * scale);
        value += (now > value ? rise : fall) * (now - value);
    };

    follow(measured.rms, total);
    follow(measured.low, low);
    follow(measured.mid, mid);
    follow(measured.high, high);

    for (auto i = 0u; i < stones.size(); ++i)
        measured.stones[i] = stones[i].envelope();

    measured.heart = heart.envelope();
    measured.limiterGain = limiter.lowestGain();
    board.write(measured);
}

void Mixer::process(float* left, float* right, int numSamples) noexcept
{
    auto noDenormals = MakeASound::ScopedNoDenormals {};
    auto event = Event {};

    while (events.pop(event))
        handle(event);

    for (auto done = 0; done < numSamples; done += chunkSize)
        renderChunk(left + done, right + done, std::min(chunkSize, numSamples - done));

    if (source != nullptr)
        renderSource(left, right, numSamples);

    for (auto n = 0; n < numSamples; ++n)
    {
        auto gain = masterGain.next();
        left[n] *= gain;
        right[n] *= gain;
    }

    limiter.process(left, right, numSamples);

    if (numSamples > 0)
        measure(left, right, numSamples);
}
} // namespace Litho::Audio
