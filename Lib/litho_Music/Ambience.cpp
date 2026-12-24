#include <litho_Music/Ambience.h>

namespace Litho::Music
{
void Wind::reset(Rng& rng)
{
    gusts.reset(rng, 0.13f);

    for (auto& channel: channels)
    {
        channel = {};
        channel.slow.reset(rng, 0.21f);
        channel.quick.reset(rng, 0.9f);
        channel.tone.reset(rng, 0.17f);
    }
}

void Wind::render(const Controls& controls, Rng& rng, StereoBlock& out)
{
    auto gust = gusts.advance(rng, timing.blockSeconds);
    auto glide = timing.glide(0.12f);
    auto calm = 1.f - 0.35f * controls.dawn;

    for (auto c = std::size_t {0}; c < channels.size(); ++c)
    {
        auto& channel = channels[c];
        auto slow = channel.slow.advance(rng, timing.blockSeconds);
        auto quick = channel.quick.advance(rng, timing.blockSeconds);
        auto tone = channel.tone.advance(rng, timing.blockSeconds);
        auto strength = 0.55f * gust + 0.3f * slow + 0.15f * quick;
        auto force = strength * strength * calm;

        channel.body.set(210.f + 620.f * strength, 0.8f, timing.sampleRate);
        channel.hiss.set(3200.f + 1500.f * quick, 0.6f, timing.sampleRate);
        channel.whistle.set(420.f + 240.f * tone, 22.f, timing.sampleRate);

        channel.bodyGain.aim(0.012f + 0.085f * force, glide);
        channel.hissGain.aim(0.0012f + 0.007f * force, glide);
        channel.whistleGain.aim(0.05f * force * force, glide);

        auto& target = c == 0 ? out.left : out.right;

        for (auto& sample: target)
        {
            auto noise = rng.bipolar();
            sample += channel.bodyGain.next() * channel.body.band(noise)
                      + channel.hissGain.next() * channel.hiss.high(noise)
                      + channel.whistleGain.next() * channel.whistle.band(noise);
        }
    }
}

void Water::reset(Rng& rng)
{
    laps = {};
    bubbles = {};

    for (auto& lap: laps)
        lap.wait = rng.range(0.3f, 3.f);
}

void Water::startBubble(Rng& rng, float level)
{
    for (auto& bubble: bubbles)
    {
        if (bubble.age < bubble.length)
            continue;

        bubble.age = 0.f;
        bubble.length = rng.range(0.05f, 0.11f);
        bubble.hz = rng.range(420.f, 1250.f);
        bubble.level = level * rng.range(0.3f, 1.f);
        bubble.phase = 0.f;
        bubble.pan = Pan::at(rng.range(-0.7f, 0.7f));
        bubble.gain.set(0.f);
        return;
    }
}

void Water::render(const Controls& controls, Rng& rng, StereoBlock& out)
{
    auto loudness = 1.f - 0.3f * controls.calling;

    for (auto& lap: laps)
    {
        lap.wait -= timing.blockSeconds;
        lap.age += timing.blockSeconds;

        if (lap.wait <= 0.f)
        {
            lap.wait = rng.range(2.2f, 5.5f);
            lap.age = 0.f;
            lap.rise = rng.range(0.16f, 0.4f);
            lap.fall = rng.range(0.3f, 0.7f);
            lap.level = rng.range(0.3f, 1.f);
            lap.pan = Pan::at(rng.range(-0.8f, 0.8f));
        }

        auto shape = lap.age < lap.rise ? smoothBetween(0.f, lap.rise, lap.age)
                                        : std::exp((lap.rise - lap.age) / lap.fall);
        shape *= lap.level;

        if (shape > 0.35f && rng.chance(timing.blockSeconds * 5.f))
            startBubble(rng, shape);

        lap.filter.set(330.f + 950.f * shape, 1.3f, timing.sampleRate);
        lap.gain.aim(0.042f * shape * shape * loudness, timing.glide(0.02f));

        for (auto n = 0; n < blockSize; ++n)
        {
            auto value = lap.gain.next() * lap.filter.band(rng.bipolar());
            out.add(n, value * lap.pan.left, value * lap.pan.right);
        }
    }

    for (auto& bubble: bubbles)
    {
        if (bubble.age >= bubble.length)
            continue;

        bubble.age += timing.blockSeconds;
        auto progress = clamp01(bubble.age / bubble.length);
        auto shape = (1.f - progress) * (1.f - progress)
                     * smoothBetween(0.f, 0.004f, bubble.age);
        bubble.gain.aim(0.014f * bubble.level * shape * loudness, 1.f);

        auto hz = bubble.hz * (1.f + 0.45f * progress * progress);
        auto increment = hz / timing.sampleRate;

        for (auto n = 0; n < blockSize; ++n)
        {
            auto value = bubble.gain.next() * sineTurns(bubble.phase);
            bubble.phase = wrapPhase(bubble.phase + increment);
            out.add(n, value * bubble.pan.left, value * bubble.pan.right);
        }
    }
}

void Crickets::reset(Rng& rng)
{
    // Close to B7, D8 and E8, so the night hums in the key of the stones.
    static constexpr auto pitches =
        std::array {3951.f, 4699.f, 4699.f, 5274.f, 3951.f, 4699.f, 5274.f};
    static constexpr auto places =
        std::array {-0.85f, 0.7f, -0.25f, 0.95f, 0.35f, -0.6f, 0.1f};
    static constexpr auto quietPoints =
        std::array {0.42f, 0.3f, 0.78f, 0.55f, 0.2f, 0.66f, 0.48f};

    for (auto i = std::size_t {0}; i < singers.size(); ++i)
    {
        auto& singer = singers[i];
        singer = {};
        singer.trills = i == 3 || i == 5;
        singer.hz = pitches[i] * rng.range(0.988f, 1.012f);
        singer.level = rng.range(0.4f, 1.f) * (singer.trills ? 0.45f : 1.f);
        singer.quietsAt = quietPoints[i];
        singer.pulsePeriod =
            singer.trills ? rng.range(0.021f, 0.025f) : rng.range(0.028f, 0.036f);
        singer.restSeconds = rng.range(0.45f, 0.95f);
        singer.pan = Pan::at(places[i]);
        singer.timer = rng.range(0.2f, 2.5f);
    }
}

void Crickets::render(const Controls& controls, Rng& rng, StereoBlock& out)
{
    auto level =
        0.024f * (1.f - 0.45f * controls.calling) * (1.f - 0.5f * controls.dawn);

    for (auto& singer: singers)
    {
        singer.timer -= timing.blockSeconds;

        if (singer.timer <= 0.f)
        {
            if (singer.pulsesLeft > 0)
                --singer.pulsesLeft;

            if (singer.pulsesLeft > 0)
            {
                singer.timer += singer.pulsePeriod;
                singer.pulseLevel = std::min(1.f, singer.pulseLevel + 0.22f);
            }
            else
            {
                auto awake =
                    controls.dawn < singer.quietsAt && controls.bloom < 0.01f;
                auto rest = singer.trills
                                ? rng.range(1.5f, 6.f)
                                : singer.restSeconds * rng.range(0.9f, 1.25f);

                singer.pulsesLeft = 0;
                singer.timer = rest;

                if (awake)
                {
                    singer.pulsesLeft =
                        1
                        + (singer.trills ? rng.integer(70, 260) : rng.integer(3, 5));
                    singer.pulseLevel = 0.45f;
                }
            }
        }

        // The first period of a phrase is its rest, so a pulse only sounds once the
        // timer has dropped below one pulse length.
        auto sinceStart = singer.pulsePeriod - singer.timer;
        auto position = sinceStart / (singer.pulsePeriod * 0.68f);
        auto sounding = singer.pulsesLeft > 0 && position > 0.f && position < 1.f;
        auto arch = sounding ? sineTurns(position * 0.5f) : 0.f;
        singer.gain.aim(level * singer.level * singer.pulseLevel * arch * arch, 1.f);

        if (!sounding && singer.gain.value < 1.0e-7f)
        {
            singer.gain.set(0.f);
            continue;
        }

        auto increment = singer.hz * (1.f - 0.012f * position) / timing.sampleRate;

        for (auto n = 0; n < blockSize; ++n)
        {
            auto value =
                sineTurns(singer.phase) + 0.12f * sineTurns(2.f * singer.phase);
            singer.phase = wrapPhase(singer.phase + increment);
            value *= singer.gain.next();
            out.add(n, value * singer.pan.left, value * singer.pan.right);
        }
    }
}
} // namespace Litho::Music
