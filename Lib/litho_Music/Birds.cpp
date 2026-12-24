#include <litho_Music/Birds.h>

namespace Litho::Music
{
void Birds::reset(Rng& rng)
{
    struct Setup
    {
        Species species;
        float wakesAt;
        float level;
        float voicing;
        float pan;
    };

    static constexpr auto setups = std::array<Setup, 8> {{
        {Species::Blackbird, 0.46f, 1.f, 1.f, -0.6f},
        {Species::Robin, 0.54f, 0.7f, 1.f, 0.75f},
        {Species::Tit, 0.62f, 0.5f, 1.f, -0.9f},
        {Species::Finch, 0.7f, 0.55f, 1.f, 0.3f},
        {Species::Robin, 0.78f, 0.45f, 1.18f, -0.3f},
        {Species::Cuckoo, 0.85f, 0.75f, 1.f, 0.5f},
        {Species::Finch, 0.9f, 0.4f, 0.86f, 0.95f},
        {Species::Blackbird, 0.93f, 0.55f, 1.12f, 0.15f},
    }};

    for (auto i = std::size_t {0}; i < birds.size(); ++i)
    {
        auto& bird = birds[i];
        bird = {};
        bird.species = setups[i].species;
        bird.wakesAt = setups[i].wakesAt;
        bird.level = setups[i].level;
        bird.voicing = setups[i].voicing;
        bird.pan = Pan::at(setups[i].pan);
        bird.wait = rng.range(0.4f, 2.5f);
    }
}

void Birds::startPhrase(Bird& bird, Rng& rng)
{
    bird.index = 0;

    switch (bird.species)
    {
        case Species::Robin:
            bird.count = rng.integer(6, 13);
            bird.base = rng.range(2700.f, 3900.f);
            break;
        case Species::Finch:
            bird.count = rng.integer(9, 17);
            bird.base = rng.range(3600.f, 4600.f);
            break;
        case Species::Tit:
            bird.count = 2 * rng.integer(2, 5);
            bird.base = rng.range(3900.f, 4300.f);
            break;
        case Species::Blackbird:
            bird.count = rng.integer(4, 7);
            bird.base = rng.range(1750.f, 2200.f);
            break;
        case Species::Cuckoo:
            bird.count = 2 * rng.integer(2, 4);
            bird.base = 739.99f;
            break;
    }
}

Birds::Syllable Birds::nextSyllable(Bird& bird, Rng& rng)
{
    auto syllable = Syllable {};
    auto last = bird.index == bird.count - 1;
    auto progress = (float) bird.index / (float) std::max(1, bird.count - 1);

    switch (bird.species)
    {
        case Species::Robin:
            syllable.startHz = bird.base * rng.range(0.8f, 1.5f);
            syllable.endHz = syllable.startHz * rng.range(0.72f, 1.35f);
            syllable.archHz = bird.base * rng.range(-0.12f, 0.2f);
            syllable.seconds = rng.range(0.045f, 0.15f);
            syllable.gap = rng.range(0.018f, 0.09f);
            syllable.warbleHz = rng.chance(0.35f) ? rng.range(28.f, 55.f) : 0.f;
            syllable.warbleDepth = rng.range(0.02f, 0.06f);
            syllable.level = rng.range(0.45f, 1.f);
            break;
        case Species::Finch:
        {
            // An accelerating run that falls in pitch and ends in a flourish.
            auto top = bird.base * mix(1.22f, 0.92f, progress);
            syllable.startHz =
                last ? bird.base * 0.8f : top * rng.range(0.99f, 1.01f);
            syllable.endHz = last ? bird.base * 1.3f : top * 0.68f;
            syllable.archHz = last ? -0.16f * bird.base : 0.f;
            syllable.seconds = last ? 0.17f : mix(0.062f, 0.036f, progress);
            syllable.gap = mix(0.045f, 0.014f, progress) * rng.range(0.9f, 1.1f);
            syllable.level = 0.5f + 0.5f * progress;
            break;
        }
        case Species::Tit:
        {
            auto high = bird.index % 2 == 0;
            auto hz = bird.base * (high ? 1.24f : 1.f) * rng.range(0.995f, 1.005f);
            syllable.startHz = hz * 1.03f;
            syllable.endHz = hz * 0.985f;
            syllable.seconds = high ? 0.095f : 0.13f;
            syllable.gap = (high ? 0.03f : 0.065f) * rng.range(0.9f, 1.15f);
            syllable.level = high ? 0.8f : 1.f;
            break;
        }
        case Species::Blackbird:
            syllable.startHz = bird.base * rng.range(0.85f, 1.35f);
            syllable.endHz = syllable.startHz * rng.range(0.82f, 1.22f);
            syllable.archHz = bird.base * rng.range(-0.05f, 0.1f);
            syllable.seconds = rng.range(0.13f, 0.33f);
            syllable.gap = rng.range(0.03f, 0.13f);
            syllable.warbleHz = rng.range(9.f, 26.f);
            syllable.warbleDepth = rng.range(0.004f, 0.028f);
            syllable.level = rng.range(0.65f, 1.f);

            if (last)
            {
                syllable.startHz = bird.base * 2.3f;
                syllable.endHz = bird.base * 1.9f;
                syllable.warbleHz = 48.f;
                syllable.warbleDepth = 0.1f;
                syllable.level = 0.3f;
            }

            break;
        case Species::Cuckoo:
        {
            // A falling third, F#5 to D5.
            auto high = bird.index % 2 == 0;
            auto hz = high ? bird.base : bird.base * 0.7937f;
            syllable.startHz = hz * 1.012f;
            syllable.endHz = hz * 0.994f;
            syllable.seconds = high ? 0.2f : 0.3f;
            syllable.gap = high ? 0.12f : 0.75f;
            break;
        }
    }

    syllable.startHz *= bird.voicing;
    syllable.endHz *= bird.voicing;
    syllable.archHz *= bird.voicing;
    return syllable;
}

float Birds::restAfterPhrase(const Bird& bird, Rng& rng)
{
    return bird.species == Species::Cuckoo ? rng.range(6.f, 13.f)
                                           : rng.range(1.6f, 6.5f);
}

void Birds::render(const Controls& controls, Rng& rng, StereoBlock& out)
{
    auto eager = 1.f + 0.8f * controls.bloom;
    auto level =
        0.055f * (1.f - 0.65f * controls.calling) * (0.55f + 0.45f * controls.bloom);

    for (auto& bird: birds)
    {
        auto singing = bird.index < bird.count;

        if (!singing)
        {
            bird.wait -= timing.blockSeconds * eager;

            if (bird.wait > 0.f)
                continue;

            if (controls.dawn < bird.wakesAt)
            {
                bird.wait = rng.range(0.3f, 1.5f);
                continue;
            }

            startPhrase(bird, rng);
            bird.syllable = nextSyllable(bird, rng);
            bird.age = 0.f;
            bird.gain.set(0.f);
        }

        const auto& syllable = bird.syllable;
        bird.age += timing.blockSeconds;

        auto position = clamp01(bird.age / syllable.seconds);
        auto arch = sineTurns(position * 0.5f);
        auto shape = arch * (1.2f - 0.4f * position);
        auto target = level * bird.level * syllable.level * shape;
        bird.gain.aim(position < 1.f ? target : 0.f, 1.f);

        auto hz =
            syllable.startHz * std::pow(syllable.endHz / syllable.startHz, position)
            + syllable.archHz * arch;
        hz *= 1.f + syllable.warbleDepth * sineTurns(bird.age * syllable.warbleHz);
        auto increment = hz / timing.sampleRate;

        for (auto n = 0; n < blockSize; ++n)
        {
            auto value = sineTurns(bird.phase) + 0.07f * sineTurns(2.f * bird.phase);
            bird.phase = wrapPhase(bird.phase + increment);
            value *= bird.gain.next();
            out.add(n, value * bird.pan.left, value * bird.pan.right);
        }

        if (bird.age >= syllable.seconds + syllable.gap)
        {
            ++bird.index;
            bird.age = 0.f;

            if (bird.index < bird.count)
                bird.syllable = nextSyllable(bird, rng);
            else
                bird.wait = restAfterPhrase(bird, rng);
        }
    }
}
} // namespace Litho::Music
