#include "Sounds.h"

namespace Litho::Audio::Sounds
{
namespace
{
constexpr auto pentatonic = std::array {0, 2, 4, 7, 9};

// Degrees count up the D major pentatonic; 5 is an octave.
float degreeToHertz(float rootHertz, int degree) noexcept
{
    auto octave = degree >= 0 ? degree / 5 : -((4 - degree) / 5);
    auto step = pentatonic[static_cast<std::size_t>(degree - octave * 5)];
    return rootHertz * std::exp2(static_cast<float>(octave * 12 + step) / 12.f);
}

// Contact force to loudness: opens quickly, never runs away.
float loudnessOf(float impulse) noexcept
{
    return 1.f - std::exp(-1.8f * std::max(impulse, 0.f));
}

Layer noise(FilterShape shape, float from, float to, float q, float gain) noexcept
{
    auto layer = Layer {};
    layer.kind = LayerKind::Noise;
    layer.shape = shape;
    layer.from = from;
    layer.to = to;
    layer.q = q;
    layer.gain = gain;
    return layer;
}

Layer sine(float from, float to, float sweep, float gain) noexcept
{
    auto layer = Layer {};
    layer.kind = LayerKind::Sine;
    layer.from = from;
    layer.to = to;
    layer.sweep = sweep;
    layer.gain = gain;
    return layer;
}

Layer timed(Layer layer, float delay, float attack, float t60) noexcept
{
    layer.delay = delay;
    layer.attack = attack;
    layer.t60 = t60;
    return layer;
}

VoiceSpec grassStep(float force, Random& random) noexcept
{
    auto spec = VoiceSpec {};
    auto tone = random.range(0.8f, 1.25f);
    auto toe = random.range(0.05f, 0.08f);

    auto brush = noise(FilterShape::Band, 2300.f * tone, 1300.f * tone, 0.7f, 0.085f);
    brush.sweep = 0.09f;
    auto blades =
        noise(FilterShape::Band, 4600.f * tone, 5600.f * tone, 0.9f, 0.03f);
    auto earth = noise(FilterShape::Low, 260.f * tone, 120.f, 0.7f, 0.16f);

    spec.layers[0] = timed(brush, 0.f, 0.014f, random.range(0.11f, 0.17f));
    spec.layers[1] = timed(blades, toe, 0.022f, random.range(0.08f, 0.14f));
    spec.layers[2] = timed(earth, 0.f, 0.004f, 0.09f);
    spec.layers[3] = timed(sine(115.f * tone, 58.f, 0.05f, 0.3f), 0.f, 0.004f, 0.13f);
    spec.gain = (0.35f + 0.65f * force) * random.range(0.8f, 1.1f);
    return spec;
}

VoiceSpec stoneStep(float force, Random& random) noexcept
{
    auto spec = VoiceSpec {};
    auto tone = random.range(0.86f, 1.16f);
    auto toe = random.range(0.045f, 0.075f);

    constexpr auto pitches = std::array {410.f, 960.f, 1730.f, 2640.f, 3900.f, 5600.f};
    constexpr auto gains = std::array {0.2f, 0.16f, 0.2f, 0.17f, 0.12f, 0.08f};

    for (auto i = 0u; i < pitches.size(); ++i)
        spec.modes[i] = {pitches[i] * tone * random.vary(0.05f),
                         random.range(0.03f, 0.055f),
                         gains[i] * random.vary(0.4f)};

    spec.contact = {0.8f, 0.0006f, 0.35f, 0.004f};

    auto scuff = noise(FilterShape::Band, 3100.f * tone, 4300.f * tone, 0.7f, 0.035f);
    auto click = noise(FilterShape::High, 4200.f, 4200.f, 0.7f, 0.06f);

    spec.layers[0] = timed(click, 0.f, 0.0003f, 0.014f);
    spec.layers[1] = timed(scuff, toe, 0.01f, random.range(0.05f, 0.09f));
    auto thud = sine(random.range(125.f, 205.f),
                     random.range(62.f, 95.f),
                     random.range(0.02f, 0.045f),
                     random.range(0.13f, 0.25f));
    spec.layers[2] = timed(thud, random.range(0.f, 0.006f), 0.002f, 0.1f);
    spec.gain = (0.35f + 0.65f * force) * random.range(0.8f, 1.1f);
    return spec;
}

VoiceSpec pebbleStep(float force, Random& random) noexcept
{
    auto spec = VoiceSpec {};
    auto tone = random.range(0.85f, 1.2f);

    for (auto i = 0u; i < spec.modes.size(); ++i)
        spec.modes[i] = {1500.f * std::exp2(static_cast<float>(i) * 0.27f) * tone
                             * random.vary(0.08f),
                         random.range(0.018f, 0.045f),
                         0.3f * random.vary(0.4f)};

    spec.grains = {150.f + 90.f * force, random.range(0.12f, 0.19f), 0.8f};

    auto crunch = noise(FilterShape::Band, 2900.f * tone, 4200.f * tone, 0.6f, 0.15f);
    auto bed = noise(FilterShape::Low, 420.f, 210.f, 0.7f, 0.1f);

    spec.layers[0] = timed(crunch, 0.f, 0.001f, 0.6f);
    spec.layers[1] = timed(bed, 0.f, 0.006f, 0.12f);
    spec.layers[2] = timed(sine(130.f * tone, 70.f, 0.04f, 0.2f), 0.f, 0.004f, 0.1f);
    spec.gain = (0.35f + 0.65f * force) * random.range(0.8f, 1.1f);
    return spec;
}

VoiceSpec waterStep(float force, Random& random) noexcept
{
    auto spec = VoiceSpec {};
    auto tone = random.range(0.85f, 1.2f);

    auto splash = noise(FilterShape::Band, 5200.f * tone, 620.f * tone, 0.75f, 0.13f);
    splash.sweep = 0.2f + 0.12f * force;
    auto spray = noise(FilterShape::High, 5000.f, 5000.f, 0.7f, 0.022f);

    // Air caught under the foot: each bubble's pitch climbs as it closes.
    auto bubble = [&](float delay, float level)
    {
        auto pitch = random.range(380.f, 900.f);
        auto layer = sine(pitch, pitch * random.range(1.6f, 2.3f), 0.07f, level);
        return timed(layer, delay, 0.004f, random.range(0.05f, 0.1f));
    };

    spec.layers[0] = timed(splash, 0.f, 0.006f, 0.26f + 0.2f * force);
    spec.layers[1] = timed(spray, 0.02f, 0.03f, 0.2f + 0.15f * force);
    spec.layers[2] = bubble(random.range(0.03f, 0.07f), 0.15f);
    spec.layers[3] = bubble(random.range(0.09f, 0.17f), 0.1f);
    spec.gain = (0.35f + 0.65f * force) * random.range(0.8f, 1.1f);
    return spec;
}

// A soft bell for the cues: the stones' own colour, an octave or two higher.
VoiceSpec bell(float hertz, float delay, float gain, float t60, float pan) noexcept
{
    auto spec = VoiceSpec {};
    spec.modes = {{{hertz, t60, 1.f},
                   {hertz * 1.0024f, t60 * 0.9f, 0.4f},
                   {hertz * 2.002f, t60 * 0.55f, 0.24f},
                   {hertz * 2.756f, t60 * 0.32f, 0.2f},
                   {hertz * 5.404f, t60 * 0.12f, 0.16f},
                   {hertz * 8.93f, t60 * 0.05f, 0.1f},
                   {hertz * 0.5f, t60 * 0.5f, 0.1f},
                   {}}};
    spec.contact = {1.f, 0.0009f, 0.05f, 0.006f};
    spec.delay = delay;
    spec.gain = gain;
    spec.onStage = true;
    spec.stage = placeOnStage(pan, 0.4f);
    return spec;
}

VoiceSpec pad(float hertz, float delay, float gain, float attack, float t60, float pan) noexcept
{
    auto spec = VoiceSpec {};
    spec.layers[0] = timed(sine(hertz, hertz, 1.f, 0.6f), 0.f, attack, t60);
    spec.layers[1] =
        timed(sine(hertz * 1.0035f, hertz * 1.0035f, 1.f, 0.4f), 0.f, attack, t60);
    spec.layers[2] =
        timed(sine(hertz * 2.f, hertz * 2.f, 1.f, 0.14f), 0.f, attack * 1.3f, t60 * 0.7f);
    spec.layers[3] = timed(noise(FilterShape::Band, hertz * 2.f, hertz * 4.f, 6.f, 0.05f),
                           0.f,
                           attack * 1.2f,
                           t60 * 0.6f);
    spec.delay = delay;
    spec.gain = gain;
    spec.onStage = true;
    spec.stage = placeOnStage(pan, 0.5f);
    return spec;
}
} // namespace

VoiceSpec stoneContact(float velocity, float size, Random& random) noexcept
{
    auto force = std::clamp(velocity, 0.f, 1.f);
    auto spec = VoiceSpec {};

    // Glass on rock: a few very short, very high modes, a tick and a knock below.
    constexpr auto pitches = std::array {2350.f, 3720.f, 5480.f, 7300.f, 9650.f, 12100.f};

    for (auto i = 0u; i < pitches.size(); ++i)
        spec.modes[i] = {pitches[i] * (1.12f - 0.24f * size) * random.vary(0.02f),
                         random.range(0.03f, 0.07f),
                         0.15f * random.vary(0.3f)};

    spec.contact = {0.8f, 0.0009f - 0.0006f * force, 0.4f, 0.003f};

    auto tick = noise(FilterShape::High, 5200.f, 5200.f, 0.7f, 0.05f);
    auto knock = sine(210.f - 70.f * size, 95.f - 25.f * size, 0.03f, 0.22f + 0.14f * size);

    spec.layers[0] = timed(tick, 0.f, 0.0002f, 0.016f);
    spec.layers[1] = timed(knock, 0.f, 0.0015f, 0.09f + 0.07f * size);
    spec.gain = 0.012f + 0.79f * force * force;
    return spec;
}

VoiceSpec rock(float size, float impulse, Random& random) noexcept
{
    auto bulk = std::clamp(size, 0.f, 1.f);
    auto force = loudnessOf(impulse);
    auto spec = VoiceSpec {};
    auto pitch = 2500.f * std::exp2(-2.2f * bulk) * random.vary(0.07f);

    constexpr auto ratios =
        std::array {1.f, 1.57f, 2.21f, 2.94f, 3.68f, 4.75f, 6.1f, 7.7f};

    for (auto i = 0u; i < ratios.size(); ++i)
    {
        auto high = 1.f / (1.f + 0.35f * static_cast<float>(i));
        spec.modes[i] = {pitch * ratios[i] * random.vary(0.035f),
                         (0.05f + 0.13f * bulk) * (0.4f + 0.6f * high),
                         0.4f * high * random.vary(0.45f)};
    }

    spec.contact = {0.9f, 0.0009f + 0.0007f * bulk - 0.0005f * force, 0.4f, 0.004f};

    auto grit = noise(FilterShape::Band, 5200.f - 2600.f * bulk, 3200.f, 0.7f, 0.09f);
    spec.layers[0] = timed(grit, 0.f, 0.0003f, 0.02f + 0.03f * bulk);
    spec.layers[1] =
        timed(sine(190.f, 95.f, 0.03f, 0.35f * bulk), 0.f, 0.0015f, 0.05f + 0.08f * bulk);
    spec.gain = 1.5f * force;
    return spec;
}

VoiceSpec chime(float size, float impulse, float rootHertz, Random& random) noexcept
{
    auto bulk = std::clamp(size, 0.f, 1.f);
    auto note = static_cast<int>(std::lround((1.f - bulk) * 4.f));
    auto force = loudnessOf(impulse);
    auto pitch = degreeToHertz(rootHertz * 4.f, note);
    auto ring = 2.6f + 1.6f * bulk;
    auto spec = VoiceSpec {};

    // A tube's modes heard around its strike note, with a close pair that beats.
    spec.modes = {{{pitch, ring, 0.6f},
                   {pitch * 1.0016f, ring * 0.94f, 0.36f},
                   {pitch * 0.5f, ring * 0.4f, 0.04f},
                   {pitch * 2.f, ring * 0.6f, 0.34f},
                   {pitch * 2.992f, ring * 0.42f, 0.3f},
                   {pitch * 4.17f, ring * 0.28f, 0.24f},
                   {pitch * 5.52f, ring * 0.18f, 0.2f},
                   {pitch * 7.05f, ring * 0.1f, 0.14f}}};
    spec.contact = {0.9f, 0.0006f - 0.0003f * force, 0.22f, 0.003f};

    auto ting = noise(FilterShape::High, 7000.f, 7000.f, 0.7f, 0.025f);
    spec.layers[0] = timed(ting, 0.f, 0.0002f, 0.02f);
    spec.gain = 0.4f * force * random.vary(0.08f);
    spec.key = 1 + note;
    return spec;
}

VoiceSpec mallet(float size, float impulse, Random& random) noexcept
{
    auto bulk = std::clamp(size, 0.f, 1.f);
    auto force = loudnessOf(impulse);
    auto pitch = (560.f - 230.f * bulk) * random.vary(0.05f);
    auto spec = VoiceSpec {};

    spec.modes = {{{pitch, 0.1f, 0.55f},
                   {pitch * 2.42f, 0.065f, 0.4f},
                   {pitch * 4.05f, 0.045f, 0.3f},
                   {pitch * 6.3f, 0.03f, 0.2f},
                   {pitch * 9.1f, 0.02f, 0.12f},
                   {},
                   {},
                   {}}};
    spec.contact = {1.f, 0.0013f - 0.0007f * force, 0.2f, 0.004f};
    auto knock = noise(FilterShape::Band, 1500.f, 900.f, 0.8f, 0.09f);
    spec.layers[0] = timed(knock, 0.f, 0.0005f, 0.03f);
    spec.gain = 0.55f * force;
    return spec;
}

VoiceSpec pip(float size, float impulse, Random& random) noexcept
{
    auto bulk = std::clamp(size, 0.f, 1.f);
    auto force = loudnessOf(impulse);
    auto pitch = (840.f - 300.f * bulk) * random.vary(0.04f);
    auto spec = VoiceSpec {};

    // A small tin lantern: hollow, a little loose, with glass in it.
    spec.modes = {{{pitch, 0.2f, 0.42f},
                   {pitch * 1.71f, 0.17f, 0.3f},
                   {pitch * 2.63f, 0.15f, 0.26f},
                   {pitch * 3.94f, 0.12f, 0.2f},
                   {pitch * 5.18f, 0.16f, 0.13f},
                   {pitch * 7.9f, 0.1f, 0.1f},
                   {},
                   {}}};
    spec.contact = {0.9f, 0.0011f - 0.0006f * force, 0.24f, 0.006f};
    auto rattle = noise(FilterShape::Band, 5600.f, 4800.f, 1.6f, 0.035f);
    spec.layers[0] = timed(rattle, 0.018f, 0.004f, 0.06f);
    spec.layers[1] = timed(sine(150.f, 85.f, 0.04f, 0.3f), 0.f, 0.003f, 0.1f);
    spec.gain = 0.45f * force;
    return spec;
}

VoiceSpec footstep(Surface surface, float intensity, Random& random) noexcept
{
    auto force = std::clamp(intensity, 0.f, 1.f);

    auto make = [&]
    {
        switch (surface)
        {
            case Surface::Grass: return grassStep(force, random);
            case Surface::Stone: return stoneStep(force, random);
            case Surface::Pebbles: return pebbleStep(force, random);
            case Surface::Water: return waterStep(force, random);
        }

        return grassStep(force, random);
    };

    // Steps are constant company: they sit some 20 dB under a stone's strike.
    auto spec = make();
    spec.gain *= 0.25f;
    return spec;
}

VoiceSpec jump(Random& random) noexcept
{
    auto spec = VoiceSpec {};
    auto tone = random.range(0.93f, 1.08f);

    // A wound spring letting go, and the air Pip leaves behind.
    spec.modes = {{{1180.f * tone, 0.12f, 0.12f}, {1905.f * tone, 0.09f, 0.08f}}};
    spec.contact = {0.7f, 0.001f, 0.1f, 0.004f};

    auto air = noise(FilterShape::Band, 700.f * tone, 2300.f * tone, 0.8f, 0.09f);
    air.sweep = 0.16f;
    spec.layers[0] = timed(air, 0.f, 0.035f, 0.16f);
    spec.layers[1] =
        timed(sine(240.f * tone, 560.f * tone, 0.16f, 0.12f), 0.f, 0.012f, 0.2f);
    spec.layers[2] = timed(sine(130.f, 70.f, 0.05f, 0.2f), 0.f, 0.004f, 0.1f);
    spec.gain = 0.5f;
    return spec;
}

void land(Surface surface, float intensity, Random& random, Group& group) noexcept
{
    auto force = std::clamp(intensity, 0.f, 1.f);

    auto first = footstep(surface, 0.4f + 0.6f * force, random);
    first.gain *= 0.85f;
    group.add(first);

    auto second = footstep(surface, 0.3f + 0.5f * force, random);
    second.delay = random.range(0.018f, 0.04f);
    second.gain *= 0.7f;
    group.add(second);

    auto weight = VoiceSpec {};
    weight.layers[0] =
        timed(sine(120.f, 46.f, 0.06f, 0.55f), 0.f, 0.004f, 0.16f + 0.1f * force);
    weight.layers[1] =
        timed(noise(FilterShape::Low, 300.f, 110.f, 0.7f, 0.2f), 0.f, 0.003f, 0.1f);
    weight.gain = 0.08f + 0.26f * force;
    group.add(weight);

    auto rattle = pip(0.5f, 0.1f + 0.25f * force, random);
    rattle.delay = random.range(0.01f, 0.03f);
    rattle.gain *= 0.6f;
    group.add(rattle);
}

VoiceSpec whoosh(float intensity, Random& random) noexcept
{
    auto force = std::clamp(intensity, 0.f, 1.f);
    auto tone = random.range(0.9f, 1.12f) * (0.8f + 0.4f * force);
    auto spec = VoiceSpec {};

    auto rising = noise(FilterShape::Band, 380.f * tone, 1700.f * tone, 1.7f, 0.16f);
    rising.sweep = 0.12f;
    auto falling = noise(FilterShape::Band, 1700.f * tone, 520.f * tone, 1.5f, 0.12f);
    falling.sweep = 0.16f;
    auto edge = noise(FilterShape::Band, 3400.f * tone, 5200.f * tone, 1.f, 0.045f);

    spec.layers[0] = timed(rising, 0.f, 0.085f, 0.1f);
    spec.layers[1] = timed(falling, 0.075f, 0.03f, 0.2f);
    spec.layers[2] = timed(edge, 0.04f, 0.05f, 0.08f);
    spec.gain = 0.15f + 0.55f * force;
    return spec;
}

void splash(float intensity, Random& random, Group& group) noexcept
{
    auto force = std::clamp(intensity, 0.f, 1.f);
    auto tone = random.range(0.9f, 1.12f) * (1.12f - 0.24f * force);

    // The sheet of water thrown up, and the hole it leaves.
    auto sheet = VoiceSpec {};
    auto wash = noise(FilterShape::Band, 3800.f * tone, 480.f * tone, 0.7f, 0.2f);
    wash.sweep = 0.22f + 0.2f * force;
    auto spray = noise(FilterShape::High, 4600.f, 4600.f, 0.7f, 0.035f);
    auto hollow = random.range(150.f, 190.f);

    sheet.layers[0] = timed(wash, 0.f, 0.007f, 0.3f + 0.4f * force);
    sheet.layers[1] = timed(spray, 0.015f, 0.03f, 0.25f + 0.35f * force);
    sheet.layers[2] =
        timed(sine(hollow, 0.45f * hollow, 0.09f, 0.4f), 0.f, 0.006f, 0.22f);
    sheet.layers[3] = timed(sine(1.3f * hollow, 3.1f * hollow, 0.12f, 0.16f),
                            0.11f,
                            0.012f,
                            0.14f);
    sheet.gain = 0.08f + 0.36f * force;
    group.add(sheet);

    // Drops that fall back, each a small ringing bubble.
    auto drops = VoiceSpec {};

    for (auto i = 0u; i < drops.modes.size(); ++i)
        drops.modes[i] = {720.f * std::exp2(static_cast<float>(i) * 0.24f) * tone
                              * random.vary(0.07f),
                          random.range(0.03f, 0.07f),
                          0.2f * random.vary(0.4f)};

    drops.contact.strength = 0.f;
    drops.contact.noise = 0.f;
    drops.grains = {22.f + 40.f * force, 0.35f + 0.5f * force, 0.7f};
    drops.delay = random.range(0.1f, 0.16f);
    drops.gain = 0.08f + 0.2f * force;
    group.add(drops);
}

void cue(Cue cue, float rootHertz, Random& random, Group& group) noexcept
{
    auto note = [&](int degree) { return degreeToHertz(rootHertz, degree); };

    switch (cue)
    {
        case Cue::Correct:
            group.add(bell(note(8), 0.f, 0.1f, 1.1f, -0.15f));
            group.add(bell(note(10), 0.075f, 0.13f, 1.6f, 0.15f));
            break;

        case Cue::Wrong:
        {
            // Two muted low notes stepping down, felt more than heard.
            auto delay = 0.f;

            for (auto degree: {-6, -8})
            {
                auto spec = bell(note(degree), delay, 0.3f, 0.5f, 0.f);
                spec.contact = {1.f, 0.0045f, 0.02f, 0.01f};
                spec.layers[0] = timed(
                    noise(FilterShape::Low, 420.f, 160.f, 0.7f, 0.12f), 0.f, 0.006f, 0.16f);
                spec.stage = placeOnStage(0.f, 0.2f);
                group.add(spec);
                delay += 0.17f;
            }

            break;
        }

        case Cue::RoundComplete:
        {
            auto delay = 0.f;

            for (auto degree: {5, 7, 8, 9, 10, 12})
            {
                auto pan = random.range(-0.5f, 0.5f);
                group.add(bell(note(degree), delay, 0.13f, 2.4f, pan));
                delay += 0.095f;
            }

            group.add(pad(note(-5), 0.f, 0.11f, 0.35f, 2.8f, 0.f));
            group.add(pad(note(0), 0.05f, 0.08f, 0.45f, 2.8f, -0.4f));
            group.add(pad(note(3), 0.1f, 0.07f, 0.5f, 2.8f, 0.4f));
            break;
        }

        case Cue::Finale:
        {
            auto delay = 0.35f;

            group.add(pad(note(-10), 0.f, 0.11f, 1.5f, 13.f, 0.f));
            group.add(pad(note(-5), 0.05f, 0.09f, 1.6f, 13.f, -0.3f));
            group.add(pad(note(-2), 0.1f, 0.075f, 1.7f, 12.f, 0.3f));
            group.add(pad(note(0), 0.2f, 0.065f, 1.8f, 12.f, -0.5f));
            group.add(pad(note(2), 0.3f, 0.055f, 1.9f, 11.f, 0.5f));

            for (auto degree: {0, 2, 3, 5, 7, 8, 9, 10, 12, 13, 15})
            {
                auto height = static_cast<float>(degree) / 15.f;
                auto pan = random.range(-0.7f, 0.7f);
                auto gain = 0.12f - 0.045f * height;
                group.add(bell(note(degree), delay, gain, 5.f - 1.5f * height, pan));
                delay += 0.115f + 0.02f * height;
            }

            // The arrival: root, third and fifth together.
            for (auto degree: {0, 5, 7, 8})
                group.add(bell(note(degree),
                               delay + 0.12f,
                               0.1f,
                               7.f,
                               random.range(-0.4f, 0.4f)));

            break;
        }
    }
}
} // namespace Litho::Audio::Sounds
