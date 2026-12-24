#include "Sound.h"

#include <litho_Core/Layout.h>

#include <eacp/Core/Utils/Console.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace Litho
{
namespace
{
constexpr auto offlineRate = 48000;
constexpr auto offlineBlock = 512;

struct Knock
{
    Audio::Body body = Audio::Body::Rock;
    float size = 0.f;
    float impulse = 0.f;
};

Audio::Settings engineSettings(const Options& options)
{
    auto settings = Audio::Settings {};
    settings.seed = (unsigned int) options.seed;
    settings.heartFrequency = heart().frequency;
    settings.heartPosition =
        heart().position + Vec3 {0.f, Layout::heartHeight * 0.5f, 0.f};

    for (const auto& stone: stones())
        settings.stones[(std::size_t) stone.index].frequency = stone.frequency;

    return settings;
}

Audio::Surface heard(Surface surface)
{
    switch (surface)
    {
        case Surface::Grass:
            return Audio::Surface::Grass;
        case Surface::Stone:
            return Audio::Surface::Stone;
        case Surface::Pebbles:
            return Audio::Surface::Pebbles;
        case Surface::Water:
            return Audio::Surface::Water;
    }

    return Audio::Surface::Grass;
}

// How many rocks may sound at once, and how many more each second.
constexpr auto rocksAtOnce = 5.f;
constexpr auto rocksPerSecond = 9.f;

// Rocks shaken loose land at 0.6 to 1.8 m/s; what Pip kicks goes at 3 to 4.
float rockImpulse(float speed)
{
    return std::min(std::pow(std::max(speed, 0.f) / 1.6f, 1.2f), 1.2f);
}

// Hanging chimes only swing: they meet at 0.25 to 0.5 m/s, and ring out at that.
float chimeImpulse(float speed)
{
    return std::min(1.2f * std::pow(std::max(speed, 0.f), 1.2f), 0.6f);
}

float hardnessOf(const Impact& impact)
{
    if (impact.other == Matter::Pip)
        return 0.22f;

    if (impact.other != Matter::Ground)
        return 1.f;

    switch (impact.surface)
    {
        case Surface::Grass:
            return 0.55f;
        case Surface::Stone:
            return 1.f;
        case Surface::Pebbles:
            return 0.8f;
        case Surface::Water:
            return 0.2f;
    }

    return 1.f;
}

// Everything the physics says about a contact becomes a sound here.
Knock knockOf(const Impact& impact)
{
    if (impact.body == Impact::Body::Chime)
    {
        // Chime 0 is the lowest.
        auto last = Layout::chimeCount - 1;
        auto index = std::clamp(impact.index, 0, last);
        auto size = 1.f - (float) index / (float) last;
        return {Audio::Body::Chime, size, chimeImpulse(impact.speed)};
    }

    constexpr auto smallest = Layout::looseRockSmallest;
    constexpr auto largest = Layout::looseRockLargest;
    auto size = saturate((impact.radius - smallest) / (largest - smallest));

    // Soft ground and Pip's foot give; stone does not.
    auto impulse = rockImpulse(impact.speed) * hardnessOf(impact);
    return {Audio::Body::Rock, size, impulse};
}

// A mallet's knock on each kind of ground: the body it finds and how much it gives.
Knock malletOn(Surface surface, float strength)
{
    switch (surface)
    {
        case Surface::Grass:
            return {Audio::Body::Mallet, 1.f, 0.4f * strength};
        case Surface::Stone:
            return {Audio::Body::Mallet, 0.15f, 0.95f * strength};
        case Surface::Pebbles:
            return {Audio::Body::Mallet, 0.45f, 0.65f * strength};
        case Surface::Water:
            return {Audio::Body::Mallet, 0.9f, 0.15f * strength};
    }

    return {};
}

const char* nameOf(Surface surface)
{
    switch (surface)
    {
        case Surface::Grass:
            return "grass";
        case Surface::Stone:
            return "stone";
        case Surface::Pebbles:
            return "pebbles";
        case Surface::Water:
            return "water";
    }

    return "";
}

const char* nameOf(Sound::Cue cue)
{
    constexpr auto names = std::array {"start",
                                       "your-turn",
                                       "correct",
                                       "wrong",
                                       "round-complete",
                                       "finale",
                                       "free-play"};
    return names[(std::size_t) cue];
}
} // namespace

Sound::ScoreSource::ScoreSource(Music::Score& scoreToPlay)
    : score(scoreToPlay)
{
}

void Sound::ScoreSource::prepare(double sampleRate, int maxBlockSize)
{
    score.prepare(sampleRate, maxBlockSize);
    wasCleared = true;
}

void Sound::ScoreSource::render(float* left, float* right, int numSamples) noexcept
{
    score.render(left, right, numSamples);

    if (copy != nullptr)
        copy->append(left, right, numSamples);
}

bool Sound::ScoreSource::takeCleared()
{
    return std::exchange(wasCleared, false);
}

Sound::Sound(const Options& options)
    : score((std::uint32_t) options.seed)
    , engine(engineSettings(options))
    , rockAllowance(rocksAtOnce)
    , isOffline(!options.out.empty() || options.mute)
    , wavPath(options.wav)
    , log(!options.wav.empty())
{
    engine.setSource(&source);

    if (!wavPath.empty())
        source.copy = &scoreRecording;

    if (!isOffline && !engine.start())
    {
        eacp::Console::print("No audio output: playing without sound.");
        isOffline = true;
    }

    if (isOffline)
        engine.prepareOffline(offlineRate, offlineBlock);

    source.takeCleared();
}

Sound::~Sound()
{
    engine.stop();

    if (!wavPath.empty())
        writeRecording();
}

// Beside the recording: what the score plays in it alone, and what was asked for.
void Sound::writeRecording() const
{
    if (!recording.write(wavPath, offlineRate)
        || !scoreRecording.write(wavPath + ".score.wav", offlineRate)
        || !log.write(wavPath + ".txt"))
        eacp::Console::print("Could not write " + wavPath);
}

void Sound::note(std::string_view kind,
                 std::string_view detail,
                 float amount,
                 const Vec3& position)
{
    log.add(kind, detail, amount, length(position - listener.position));
}

void Sound::update()
{
    engine.update();

    if (!source.takeCleared())
        return;

    score.setDawn(dawn);
    score.setCalling(calling);
    score.setLayers(layers);
}

void Sound::step(float dt)
{
    playChimes(dt);
    playImpacts(dt);

    if (isOffline)
        renderStep(dt);

    log.advance(dt);
}

void Sound::renderStep(float dt)
{
    unrendered += (double) dt * offlineRate;

    // Steps are a whole number of samples long but for the float's rounding.
    auto count = (int) std::floor(unrendered + 1e-3);
    unrendered -= count;

    left.resize((std::size_t) count);
    right.resize((std::size_t) count);
    engine.renderOffline(left.data(), right.data(), count);

    if (wavPath.empty())
        return;

    recording.append(left.data(), right.data(), count);
    log.limited(engine.levels().limiterGain);
}

void Sound::playChimes(float dt)
{
    for (auto& chime: chimes)
    {
        chime.seconds -= dt;

        if (chime.seconds <= 0.f)
            engine.impact(
                Audio::Body::Chime, chime.size, chime.impulse, chime.position);
    }

    std::erase_if(chimes, [](const Chime& chime) { return chime.seconds <= 0.f; });
}

SoundLevels Sound::levels() const
{
    auto heard = engine.levels();

    auto result = SoundLevels {};
    result.stones = heard.stones;
    result.heart = heard.heart;
    result.rms = heard.rms;
    result.low = heard.low;
    result.mid = heard.mid;
    result.high = heard.high;
    return result;
}

void Sound::stoneStruck(int stone, const Vec3& position, float strength)
{
    engine.strikeStone(stone, 0.25f + 0.75f * saturate(strength), position);
    note("strike", std::to_string(stone), strength, position);

    // While a lost device is away these would pile up and all sound on its return.
    if (isOffline || engine.isRunning())
        score.noteStruck(stone);
}

void Sound::groundStruck(const Vec3& position, Surface surface, float strength)
{
    note("ground-strike", nameOf(surface), strength, position);
    auto force = saturate(strength);
    auto knock = malletOn(surface, force);
    engine.impact(knock.body, knock.size, knock.impulse, position);

    // The ground's own voice under the mallet's: rustle, grit, clack or splash.
    engine.footstep(heard(surface), force, position);
}

void Sound::stoneSung(int stone)
{
    const auto& info = stoneOrHeart(stone);
    auto middle = info.position + Vec3 {0.f, info.height * 0.55f, 0.f};
    engine.singStone(stone, 0.85f, middle);
    note("sung", std::to_string(stone), 0.85f, middle);
}

void Sound::heartCall()
{
    engine.heartNote(0.9f);
    note("heart", "-", 0.9f, heart().position);
}

void Sound::hush()
{
    log.add("hush", "-", 1.f);
    engine.hush();

    if (isOffline || engine.isRunning())
        score.wrong();
}

void Sound::malletSwung(const Vec3& position)
{
    note("whoosh", "-", 0.6f, position);
    engine.whoosh(0.6f, position + Vec3 {0.f, 0.7f, 0.f});
}

void Sound::footstep(const Vec3& position, Surface surface, float speed)
{
    auto effort = saturate(speed / Pip::runSpeed);
    note("step", nameOf(surface), effort, position);
    engine.footstep(heard(surface), 0.2f + 0.7f * effort, position);
}

void Sound::waded(const Wading& wading)
{
    constexpr auto fastest = 0.66f * Pip::runSpeed;
    constexpr auto hardestEntry = 6.f;

    // A walk in is a ripple; a run and jump is a splash.
    if (wading.entered)
    {
        auto force = saturate(length(wading.velocity) / hardestEntry);
        note("splash", "-", force, wading.position);
        engine.splash(force, wading.position);
    }

    auto along = Vec3 {wading.velocity.x, 0.f, wading.velocity.z};
    auto depth = smoothstep(0.f, 0.3f, wading.depth);
    auto push = saturate(length(along) / fastest) * (0.55f + 0.45f * depth);
    note("wade", "-", push, wading.position);
    engine.wade(push, wading.position);
}

void Sound::jumped(const Vec3& position, Surface surface)
{
    note("jump", nameOf(surface), 1.f, position);
    engine.jump(position);
    engine.footstep(heard(surface), 0.5f, position);
}

void Sound::landed(const Vec3& position, Surface surface, float speed)
{
    // A standing jump lands at about 4 m/s.
    note("land", nameOf(surface), speed, position);
    engine.land(heard(surface), saturate(speed / 6.f), position);
}

void Sound::impact(const Impact& impact)
{
    impacts.push_back(impact);
}

void Sound::playImpacts(float dt)
{
    rockAllowance = std::min(rockAllowance + rocksPerSecond * dt, rocksAtOnce);

    for (auto& rest: chimeRests)
        rest -= dt;

    std::ranges::sort(impacts, std::ranges::greater {}, &Impact::speed);

    for (const auto& impact: impacts)
        if (impact.body == Impact::Body::Chime)
            playChimeKnock(impact);
        else
            playRock(impact);

    impacts.clear();
}

void Sound::playRock(const Impact& impact)
{
    // What Pip kicks himself always sounds.
    auto isKicked = impact.other == Matter::Pip;

    if (rockAllowance < 1.f && !isKicked)
    {
        note("rock-dropped", "-", impact.speed, impact.position);
        return;
    }

    rockAllowance = std::max(rockAllowance - 1.f, 0.f);
    auto knock = knockOf(impact);
    engine.impact(knock.body, knock.size, knock.impulse, impact.position);
    note(isKicked ? "kick" : "rock",
         isKicked ? "pip" : nameOf(impact.surface),
         impact.speed,
         impact.position);

    if (impact.other != Matter::Ground || impact.surface == Surface::Stone
        || impact.speed < 1.f)
        return;

    // The ground answers a rock that comes down on something softer than stone.
    auto weight = 0.4f + 0.6f * knock.size;

    if (impact.surface == Surface::Water)
        engine.splash(saturate(impact.speed / 10.f) * weight, impact.position);
    else
        engine.footstep(heard(impact.surface),
                        saturate(impact.speed / 4.f) * weight,
                        impact.position);
}

void Sound::playChimeKnock(const Impact& impact)
{
    // Leaning chimes chatter: each one rings at most so often.
    constexpr auto rest = 0.12f;

    auto last = Layout::chimeCount - 1;
    auto index = (std::size_t) std::clamp(impact.index, 0, last);

    if (chimeRests[index] > 0.f)
        return;

    chimeRests[index] = rest;
    auto knock = knockOf(impact);
    engine.impact(knock.body, knock.size, knock.impulse, impact.position);
    note("chime", std::to_string(index), impact.speed, impact.position);
}

void Sound::cue(Cue cue)
{
    log.add("cue", nameOf(cue), 1.f);

    switch (cue)
    {
        case Cue::Start:
            // The Heart stirs.
            engine.heartNote(0.4f);
            break;

        case Cue::YourTurn:
            chimes.push_back({0.f, 0.25f, 0.09f, inFrontOfListener()});
            chimes.push_back({0.16f, 0.f, 0.11f, inFrontOfListener()});
            break;

        case Cue::NoteCorrect:
            engine.cue(Audio::Cue::Correct);
            break;

        case Cue::NoteWrong:
            engine.cue(Audio::Cue::Wrong);
            break;

        case Cue::RoundComplete:
            engine.cue(Audio::Cue::RoundComplete);
            break;

        case Cue::Finale:
            engine.cue(Audio::Cue::Finale);
            score.finale();
            layers = 3;
            break;

        case Cue::FreePlay:
            // All five, low to high: they are yours now.
            for (auto index = 0; index < Layout::chimeCount; ++index)
            {
                auto along = (float) index / (float) (Layout::chimeCount - 1);
                chimes.push_back(
                    {0.13f * (float) index, 1.f - along, 0.14f, inFrontOfListener()});
            }
            break;
    }
}

void Sound::roundComplete(int round)
{
    score.roundComplete(round);
    layers = round;
}

void Sound::restarted()
{
    chimes.clear();
    impacts.clear();
    engine.hush();
    score.reset();
    layers = 0;
    dawn = 0.f;
    calling = false;
}

void Sound::setDawn(float newDawn)
{
    dawn = newDawn;
    score.setDawn(dawn);
}

void Sound::setLayer(int completedRounds)
{
    layers = completedRounds;
    score.setLayers(layers);
}

void Sound::setCalling(bool isCalling)
{
    calling = isCalling;
    score.setCalling(calling);
}

void Sound::setListener(const Vec3& position, const Vec3& forward)
{
    auto right = cross(forward, Vec3 {0.f, 1.f, 0.f});

    // Looking straight up or down leaves no horizon to go by.
    if (length(right) < 1e-3f)
        return;

    listener = {position, forward, normalize(cross(right, forward))};
    engine.setListener(listener);
}

Vec3 Sound::inFrontOfListener() const
{
    return listener.position + listener.forward * 4.f;
}
} // namespace Litho
