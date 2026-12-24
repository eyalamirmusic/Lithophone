#include <litho_Music/Engine.h>
#include <litho_Music/Score.h>

namespace Litho::Music
{
namespace
{
constexpr auto sixteenthsPerBar = 4 * Score::beatsPerBar;
constexpr auto barsPerChord = 2;
constexpr auto lowestArpeggioDegree = 7;
constexpr auto highestArpeggioDegree = 18;

float softLimit(float value)
{
    constexpr auto knee = 0.6f;
    constexpr auto room = 0.35f;
    auto magnitude = std::abs(value);

    if (magnitude <= knee)
        return value;

    return std::copysign(knee + room * std::tanh((magnitude - knee) / room), value);
}

void addScaled(StereoBlock& out, const StereoBlock& in, float gain)
{
    for (auto n = std::size_t {0}; n < blockSize; ++n)
    {
        out.left[n] += in.left[n] * gain;
        out.right[n] += in.right[n] * gain;
    }
}

void applyGain(StereoBlock& block, Ramp& gain)
{
    for (auto n = std::size_t {0}; n < blockSize; ++n)
    {
        auto value = gain.next();
        block.left[n] *= value;
        block.right[n] *= value;
    }
}
} // namespace

Engine::Engine(std::uint32_t seedToUse)
    : seed(seedToUse)
    , rng(seedToUse)
{
}

void Engine::prepare(double newSampleRate)
{
    timing.setSampleRate(newSampleRate);
    samplesPerBeat = newSampleRate * Score::beatSeconds;

    drone.prepare(timing);
    lean.prepare(timing);
    pad.prepare(timing);
    bass.prepare(timing);
    shimmer.prepare(timing);
    swell.prepare(timing);
    plucks.prepare(timing);
    bells.prepare(timing);
    pluckBody.prepare(timing);
    wind.prepare(timing);
    water.prepare(timing);
    crickets.prepare(timing);
    birds.prepare(timing);
    echo.prepare(timing, (float) Score::beatSeconds * 0.75f);
    reverb.prepare(timing);

    auto stale = Command {};

    while (commands.pop(stale))
    {
    }

    requestedLayers = 0;
    position = 0;
    nextSixteenth = 0;
    available = 0;
    restarting = false;
    samplesPlayed.store(0);
    arrival.store(0.0);
    startOver();
}

void Engine::startOver()
{
    rng = Rng {seed};
    fade = 0.f;
    layers = wantedLayers = 0;
    arrivalPending = false;
    arrivalStrength = 0.f;
    controls = {};
    dip = dipHold = 0.f;
    sinceSunrise = -1.f;
    settled = 0.f;
    chordInPhrase = progression = chordIndex = barsInChord = 0;
    scheduled = {};

    drone.reset();
    lean.reset();
    pad.reset();
    bass.reset();
    shimmer.reset(rng);
    swell.reset();
    plucks.reset();
    bells.reset();
    pluckBody.reset();
    wind.reset(rng);
    water.reset(rng);
    crickets.reset(rng);
    birds.reset(rng);
    echo.reset();
    reverb.reset();

    melodyGain.set(1.f);
    padGain.set(1.f);
    masterGain.set(0.f);
    dipMix.set(0.f);

    for (auto& filter: dipFilters)
        filter.reset();

    composeArpeggio();
}

double Engine::currentBeat() const
{
    return (double) position / samplesPerBeat;
}

void Engine::render(float* left, float* right, int numSamples) noexcept
{
    auto done = 0;

    while (done < numSamples)
    {
        if (available == 0)
        {
            renderBlock();
            available = blockSize;
        }

        auto count = std::min(available, numSamples - done);
        auto start = blockSize - available;
        std::copy_n(output.left.data() + start, count, left + done);
        std::copy_n(output.right.data() + start, count, right + done);
        available -= count;
        done += count;
    }

    samplesPlayed.fetch_add(std::max(0, numSamples), std::memory_order_release);
}

void Engine::renderBlock()
{
    handleCommands();
    updateControls();
    advanceSequencer();
    playDueNotes();

    for (auto* bus: {&melody,
                     &bellBus,
                     &padBus,
                     &lowBus,
                     &swellBus,
                     &airBus,
                     &creatureBus,
                     &send,
                     &output})
        bus->clear();

    plucks.render(melody);
    pluckBody.process(melody);
    bells.render(bellBus);
    pad.render(controls, padBus);
    lean.render(controls, padBus);
    shimmer.render(controls, rng, bellBus);
    drone.render(controls, lowBus);
    bass.render(controls, lowBus);
    swell.render(rng, swellBus);
    wind.render(controls, rng, airBus);
    water.render(controls, rng, airBus);
    crickets.render(controls, rng, creatureBus);
    birds.render(controls, rng, creatureBus);

    mixDown();
    position += blockSize;
}

void Engine::handleCommands()
{
    auto command = Command {};

    // Commands sent after a reset wait until its fade has finished.
    while (!restarting && commands.pop(command))
    {
        switch (command.type)
        {
            case Command::Type::Layers:
                wantedLayers = command.value;
                break;
            case Command::Type::Struck:
                answer(command.value);
                break;
            case Command::Type::Round:
                beginRise(command.value, 0.3f + 0.1f * (float) command.value);
                break;
            case Command::Type::Finale:
                beginRise(3, 1.f);
                break;
            case Command::Type::Wrong:
                dipHold = 0.5f;
                break;
            case Command::Type::Reset:
                restarting = true;
                break;
        }
    }
}

void Engine::answer(int stone)
{
    lean.strike(stone);

    auto beat = currentBeat();
    auto eighth = std::ceil((beat + 0.06) * 2.0) * 0.5;
    auto pan = rng.range(-0.5f, 0.5f);

    auto note = ScheduledNote {};
    note.beat = eighth;
    note.degree = firstStoneDegree + stone + 2;
    note.velocity = 0.62f;
    note.pan = pan;
    note.seconds = 3.6f;
    note.brightness = 0.35f;
    schedule(note);

    note.beat = eighth + 0.25;
    note.degree = firstStoneDegree + stone + degreesPerOctave;
    note.velocity = 0.34f;
    note.pan = -pan;
    schedule(note);

    if (layers >= 2)
    {
        note.bell = true;
        note.beat = eighth + 0.5;
        note.degree += 2;
        note.velocity = 0.5f;
        schedule(note);
    }
}

void Engine::beginRise(int newLayers, float strength)
{
    constexpr auto bar = (double) Score::beatsPerBar;

    auto beat = currentBeat();
    auto target = std::ceil((beat + 1.0) / bar) * bar;
    auto alreadyRising = arrivalPending;

    if (alreadyRising)
        target = pendingArrivalBeat;

    wantedLayers = newLayers;
    arrivalPending = true;
    pendingArrivalBeat = target;
    arrivalStrength = alreadyRising ? std::max(arrivalStrength, strength) : strength;
    arrival.store(target, std::memory_order_release);
    swell.rise(strength, (float) ((target - beat) * Score::beatSeconds));

    // A run up the scale that lands on the bar line.
    auto grand = strength >= 1.f;
    auto count = grand ? 12 : 6;
    auto spacing = 1.0 / 6.0;
    auto top = grand ? 25 : 18 + newLayers;

    for (auto i = 1; i <= count; ++i)
    {
        auto note = ScheduledNote {};
        note.beat = target - spacing * (double) i;

        if (note.beat < beat)
            break;

        auto progress = 1.f - (float) i / (float) (count + 1);
        note.degree = top - i;
        note.velocity = mix(0.16f, 0.5f, progress);
        note.pan = (i % 2 == 0 ? -0.6f : 0.6f) * progress;
        note.seconds = 2.2f;
        note.brightness = 0.5f;
        schedule(note);
    }
}

void Engine::updateControls()
{
    auto seconds = timing.blockSeconds;
    auto calling = callingTarget.load(std::memory_order_relaxed) ? 1.f : 0.f;
    auto dawn = dawnTarget.load(std::memory_order_relaxed);

    auto follow = [&](float& value, float target, float time)
    { value += (target - value) * timing.glide(time); };

    follow(controls.dawn, dawn, 0.8f);
    follow(controls.calling, calling, calling > controls.calling ? 0.18f : 0.6f);
    follow(controls.arpeggio, layers >= 1 ? 1.f : 0.f, 1.5f);
    follow(controls.harmony, layers >= 2 ? 1.f : 0.f, 0.9f);
    follow(controls.bloom, layers >= 3 ? 1.f : 0.f, 0.7f);

    // After the sunrise the stones are the player's: the score makes room for them.
    constexpr auto sunriseSeconds = 11.f;
    sinceSunrise += sinceSunrise >= 0.f ? seconds : 0.f;
    follow(settled, sinceSunrise > sunriseSeconds ? 1.f : 0.f, 3.f);

    dipHold = std::max(0.f, dipHold - seconds);
    follow(dip, dipHold > 0.f ? 1.f : 0.f, dipHold > 0.f ? 0.07f : 0.28f);

    if (restarting)
    {
        fade -= seconds / 0.35f;

        if (fade <= 0.f)
        {
            startOver();
            restarting = false;
        }
    }
    else
    {
        fade = std::min(1.f, fade + seconds / 1.2f);
    }
}

void Engine::advanceSequencer()
{
    while ((double) nextSixteenth * samplesPerBeat * 0.25 <= (double) position)
    {
        playSixteenth(nextSixteenth);
        ++nextSixteenth;
    }
}

void Engine::playSixteenth(std::int64_t step)
{
    auto inBar = (int) (step % sixteenthsPerBar);

    if (inBar == 0)
        playBar(step / sixteenthsPerBar);

    if (inBar % 2 != 0)
        return;

    playStar();

    if (layers >= 1)
        playArpeggio(inBar / 2);

    // A bass pickup on the last beat and a half of some chords.
    if (layers >= 2 && inBar == 10 && barsInChord == barsPerChord
        && rng.chance(0.6f))
    {
        auto root = chords[(std::size_t) chordIndex].bassSemitones;
        bass.play(semitonesToHz(root < -4.f ? root + 7.f : root), 0.6f);
    }
}

void Engine::playBar(std::int64_t bar)
{
    auto beat = (double) (bar * Score::beatsPerBar);
    auto arriving = arrivalPending && beat >= pendingArrivalBeat - 0.01;
    auto previous = layers;

    if (arriving || !arrivalPending)
        layers = wantedLayers;

    if (arriving || (layers >= 2 && previous < 2))
    {
        chordInPhrase = progression = 0;
        playChord(progressions[0][0]);
    }
    else if (barsInChord >= barsPerChord)
    {
        if (++chordInPhrase == 4)
        {
            chordInPhrase = 0;
            progression = rng.integer(0, (int) progressions.size() - 1);
        }

        playChord(
            progressions[(std::size_t) progression][(std::size_t) chordInPhrase]);
    }

    ++barsInChord;

    if (bar % 4 == 0 && rng.chance(0.6f))
        composeArpeggio();
    else
        varyArpeggio();

    if (arriving)
    {
        arrivalPending = false;
        playArrival();
    }
}

void Engine::playChord(int index)
{
    chordIndex = index;
    barsInChord = 0;

    const auto& chord = chords[(std::size_t) index];
    shimmer.play(chord);

    if (layers >= 2)
    {
        pad.play(chord);
        bass.play(semitonesToHz(chord.bassSemitones), 1.f);
    }
}

void Engine::playArrival()
{
    swell.land(arrivalStrength);

    static constexpr auto chime = std::array {15, 18, 20, 22, 25, 27};
    auto grand = arrivalStrength >= 1.f;
    sinceSunrise = grand ? 0.f : -1.f;
    auto count = grand ? chime.size() : std::size_t {3};

    for (auto i = std::size_t {0}; i < count; ++i)
    {
        auto note = ScheduledNote {};
        note.bell = true;
        note.beat = currentBeat() + 0.055 * (double) i;
        note.degree = chime[i];
        note.velocity = arrivalStrength * mix(1.5f, 0.8f, (float) i / 5.f);
        note.pan = (i % 2 == 0 ? -0.18f : 0.18f) * (float) i;
        note.seconds = 5.5f;
        schedule(note);
    }

    for (auto degree: {5, 10, 13})
    {
        auto note = ScheduledNote {};
        note.beat = currentBeat() + 0.02 * (double) (degree - 5);
        note.degree = degree;
        note.velocity = 0.55f + 0.35f * arrivalStrength;
        note.pan = 0.08f * (float) (degree - 9);
        note.seconds = 5.f;
        schedule(note);
    }
}

void Engine::composeArpeggio()
{
    auto degree = rng.integer(9, 13);

    for (auto i = std::size_t {0}; i < arpeggio.size(); ++i)
    {
        arpeggio[i] = {degree, rng.unit()};
        degree += rng.chance(0.55f) ? rng.integer(1, 2) : -rng.integer(1, 3);

        if (degree < lowestArpeggioDegree)
            degree += 4;

        if (degree > highestArpeggioDegree)
            degree -= 5;
    }
}

void Engine::varyArpeggio()
{
    for (auto changes = rng.integer(1, 2); changes > 0; --changes)
    {
        auto& step = arpeggio[(std::size_t) rng.integer(0, 7)];
        step.degree = std::clamp(step.degree + rng.integer(-2, 2),
                                 lowestArpeggioDegree,
                                 highestArpeggioDegree);
        step.weight = rng.unit();
    }
}

void Engine::playArpeggio(int eighth)
{
    const auto& step = arpeggio[(std::size_t) eighth];
    auto onBeat = eighth % 2 == 0;
    auto calling = callingTarget.load(std::memory_order_relaxed);
    auto density = eighth == 0 ? 0.95f : onBeat ? 0.78f : 0.58f;
    density = mix(density, 0.95f, 0.5f * controls.bloom);

    if (calling)
        density = onBeat ? 0.3f : 0.f;

    if (step.weight > density)
        return;

    auto degree = step.degree;

    if (onBeat && layers >= 2)
        while (!chords[(std::size_t) chordIndex].contains(degree))
            ++degree;

    auto note = ScheduledNote {};
    note.beat = currentBeat() + (double) rng.range(0.f, 0.014f);
    note.degree = degree;
    note.velocity =
        controls.arpeggio * (onBeat ? 0.8f : 0.55f) * rng.range(0.8f, 1.f);
    note.velocity = std::max(note.velocity, 0.18f);
    note.pan = 0.55f * rng.bipolar();
    note.seconds = rng.range(2.4f, 3.6f);
    note.brightness = 0.36f + 0.2f * controls.dawn + 0.12f * controls.bloom;
    schedule(note);

    if (!calling && rng.chance(0.1f))
    {
        auto grace = note;
        grace.beat += 0.25;
        grace.degree = degree + rng.integer(1, 2);
        grace.velocity *= 0.55f;
        schedule(grace);
    }

    if (controls.bloom > 0.1f && !calling)
    {
        note.bell = true;
        note.degree = degree + degreesPerOctave;
        note.velocity *= 0.85f * controls.bloom;
        note.pan = -note.pan;
        note.seconds = 2.8f;
        schedule(note);
    }
}

void Engine::playStar()
{
    auto rate = 0.075f * (1.f - 0.5f * controls.dawn);

    if (callingTarget.load(std::memory_order_relaxed))
        rate *= 0.25f;

    if (!rng.chance(rate))
        return;

    auto note = ScheduledNote {};
    note.bell = true;
    note.beat = currentBeat() + (double) rng.range(0.f, 0.2f);
    note.degree = rng.integer(20, 28);
    note.velocity = rng.range(0.25f, 0.6f);
    note.pan = rng.range(-0.9f, 0.9f);
    note.seconds = rng.range(4.f, 6.5f);
    schedule(note);

    if (rng.chance(0.35f))
    {
        note.beat += 0.5;
        note.degree += rng.chance(0.5f) ? -2 : 1;
        note.velocity *= 0.6f;
        schedule(note);
    }
}

void Engine::schedule(const ScheduledNote& note)
{
    for (auto& slot: scheduled)
    {
        if (!slot.waiting)
        {
            slot = note;
            slot.waiting = true;
            return;
        }
    }
}

void Engine::playDueNotes()
{
    auto beat = currentBeat();

    for (auto& note: scheduled)
    {
        if (!note.waiting || note.beat > beat)
            continue;

        note.waiting = false;
        auto hz = degreeToHz(note.degree);

        if (note.bell)
            bells.start(
                BellNote {hz, 0.03f * note.velocity, note.pan, note.seconds});
        else
            plucks.start(PluckNote {hz,
                                    0.14f * note.velocity,
                                    note.brightness * (0.75f + 0.5f * note.velocity),
                                    note.pan,
                                    note.seconds},
                         rng);
    }
}

void Engine::mixDown()
{
    melodyGain.aim(1.f - 0.68f * controls.calling, 1.f);
    padGain.aim(1.f - 0.4f * controls.calling, 1.f);

    auto bellGain = melodyGain;
    applyGain(melody, melodyGain);
    applyGain(bellBus, bellGain);
    applyGain(padBus, padGain);

    auto music = StereoBlock {};
    addScaled(music, melody, 1.f);
    addScaled(music, bellBus, 0.7f);
    addScaled(music, padBus, 0.85f);
    addScaled(music, lowBus, 1.f);
    addScaled(music, swellBus, 1.f);
    echo.process(melody, music, 0.3f);

    addScaled(send, melody, 0.42f);
    addScaled(send, bellBus, 1.1f);
    addScaled(send, padBus, 0.5f + 0.15f * controls.bloom);
    addScaled(send, lowBus, 0.12f);
    addScaled(send, swellBus, 0.4f);
    addScaled(send, airBus, 0.1f);
    addScaled(send, creatureBus, 0.38f);
    reverb.process(send, 4.2f + 1.3f * controls.bloom);
    addScaled(music, send, 0.75f);

    // A dip closes a lowpass over the music; at rest the filter is bypassed.
    auto cutoff = 14000.f * std::pow(420.f / 14000.f, dip);

    for (auto& filter: dipFilters)
        filter.set(cutoff, 0.7f, timing.sampleRate);

    dipMix.aim(smoothBetween(0.f, 0.3f, dip), 1.f);

    for (auto n = std::size_t {0}; n < blockSize; ++n)
    {
        auto wet = dipMix.next();
        music.left[n] = mix(music.left[n], dipFilters[0].low(music.left[n]), wet);
        music.right[n] = mix(music.right[n], dipFilters[1].low(music.right[n]), wet);
    }

    auto shaped = std::max(0.f, fade);
    auto calm = 1.f - 0.42f * settled;
    masterGain.aim(
        calm * shaped * shaped * (3.f - 2.f * shaped) * (1.f - 0.25f * dip), 1.f);

    for (auto n = std::size_t {0}; n < blockSize; ++n)
    {
        auto gain = masterGain.next();
        output.left[n] =
            softLimit(gain * (music.left[n] + airBus.left[n] + creatureBus.left[n]));
        output.right[n] = softLimit(
            gain * (music.right[n] + airBus.right[n] + creatureBus.right[n]));
    }
}
} // namespace Litho::Music
