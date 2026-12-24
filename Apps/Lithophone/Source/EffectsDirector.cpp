#include "EffectsDirector.h"

#include "Step.h"

#include <litho_Core/Dawn.h>
#include <litho_Core/Terrain.h>

#include <algorithm>
#include <cmath>

namespace Litho
{
namespace
{
// The exposure the light effects' own radiances were tuned at.
constexpr auto tunedExposure = 1.7f;

constexpr auto warm = Vec3 {1.f, 0.78f, 0.45f};
// By day the Heart's own warm white would be lost in the sun's.
constexpr auto golden = Vec3 {1.f, 0.58f, 0.2f};
constexpr auto pale = Vec3 {0.75f, 0.85f, 1.f};
constexpr auto lanternColour = Vec3 {1.f, 0.62f, 0.28f};

constexpr auto fieldSide = 257;
constexpr auto fieldExtent = Layout::terrainRadius;

// Bursts no frame showed in time are forgotten.
constexpr auto burstMemory = 0.12f;

constexpr auto beamRampSeconds = 6.f;
constexpr auto beamInFreePlay = 0.45f;
constexpr auto riseRampSeconds = 3.f;
constexpr auto riseHoldSeconds = 20.f;
constexpr auto riseInFreePlay = 0.4f;

// The fireflies' interest in a stone.
constexpr auto callHolds = 1.5f;
constexpr auto callEnds = 6.f;

std::vector<float> sampleGround()
{
    auto heights = std::vector<float> {};
    heights.reserve((std::size_t) fieldSide * fieldSide);
    auto place = [](int sample)
    { return fieldExtent * (2.f * (float) sample / (fieldSide - 1) - 1.f); };

    for (auto row = 0; row < fieldSide; ++row)
        for (auto column = 0; column < fieldSide; ++column)
            heights.push_back(groundHeight(place(column), place(row)));

    return heights;
}

float moveToward(float value, float target, float step)
{
    return value + std::clamp(target - value, -step, step);
}
} // namespace

EffectsLook effectsLookAt(const LookState& state)
{
    constexpr auto inMoonlight = Vec3 {1.6f, 2.4f, 3.4f};
    constexpr auto inSunlight = Vec3 {5.f, 2.8f, 1.1f};

    auto look = EffectsLook {};
    look.aurora = state.aurora;
    look.fireflies = state.fireflies;
    look.moteLight = lerp(inSunlight, inMoonlight, state.stars) * state.motes;
    look.towardSun = state.towardSun;
    return look;
}

EffectsDirector::EffectsDirector(const Landmarks& landmarksToUse)
    : landmarks(landmarksToUse)
    , tuned {lights.aurora.radiance,
             lights.heartBeam.radiance,
             lights.pulses.radiance,
             lights.halos.radiance}
{
    particles.setHeightField(sampleGround(), fieldSide, fieldExtent);
    particles.setPool(
        {.level = Layout::waterLevel, .radius = Layout::poolRadius});
    lights.heartBeam.position = landmarks.heartBase;
}

void EffectsDirector::addTo(EACPModels::Render::RenderOptions& options)
{
    lights.addTo(options);
    options.effects.add(&particles.effect());
    isAdded = true;
}

void EffectsDirector::struck(const Strike& strike)
{
    if (strike.stone < 0)
    {
        lights.pulses.emit({.origin = strike.position,
                            .startTime = clock,
                            .speed = 6.f,
                            .maxRadius = 2.6f,
                            .colour = {0.4f, 0.62f, 1.f},
                            .intensity = 0.07f * strike.strength});

        if (strike.surface != Surface::Water)
            burst({.position = strike.position + Vec3 {0.f, 0.04f, 0.f},
                   .spread = 1.6f,
                   .count = 60,
                   .speed = 3.5f,
                   .colour = pale * 0.6f,
                   .lifetime = 0.6f});

        return;
    }

    const auto& stone = stones()[(std::size_t) strike.stone];
    lights.pulses.emit({.origin = strike.position,
                        .startTime = clock,
                        .speed = 14.f,
                        .maxRadius = lerp(6.f, 11.f, strike.strength),
                        .colour = stone.glyphColour,
                        .intensity = lerp(0.3f, 0.7f, strike.strength)});

    auto out = strike.position - stone.position;
    out.y = 0.f;
    out = out * (1.f / std::max(length(out), 1e-3f));
    burst({.position = strike.position + out * 0.04f,
           .direction = out + Vec3 {0.f, 0.4f, 0.f},
           .spread = 1.1f,
           .count = 90 + (int) (140.f * strike.strength),
           .speed = lerp(5.f, 9.f, strike.strength),
           .colour = stone.glyphColour});
    calls[(std::size_t) strike.stone] = {1.f, 0.f};
}

void EffectsDirector::sung(int stone)
{
    const auto& singer = stones()[(std::size_t) stone];
    lights.pulses.emit({.origin = singer.position,
                        .startTime = clock,
                        .speed = 7.f,
                        .maxRadius = 7.f,
                        .colour = singer.glyphColour,
                        .intensity = 0.55f});
    calls[(std::size_t) stone] = {0.7f, 0.f};
}

void EffectsDirector::heartCalled()
{
    lights.pulses.emit({.origin = landmarks.heartBase,
                        .startTime = clock,
                        .speed = 10.f,
                        .maxRadius = 17.f,
                        .colour = golden,
                        .intensity = 0.55f});
}

void EffectsDirector::roundCompleted()
{
    lights.pulses.emit({.origin = landmarks.heartBase,
                        .startTime = clock,
                        .speed = 7.f,
                        .maxRadius = 25.f,
                        .colour = golden,
                        .intensity = 0.65f});
}

void EffectsDirector::finaleBegan()
{
    // A peal at once, then slower ones for the wide view.
    constexpr float delays[] = {0.f, 0.8f, 1.6f, 2.4f, 3.2f, 6.f, 8.f, 10.f, 12.f};

    for (auto delay: delays)
        lights.pulses.emit({.origin = landmarks.heartBase,
                            .startTime = clock + delay,
                            .speed = 9.f,
                            .maxRadius = 26.f,
                            .colour = golden,
                            .intensity = std::max(0.8f - 0.1f * delay, 0.5f)});
}

void EffectsDirector::reset()
{
    lights.pulses.clear();
    bursts.clear();
    calls = {};
    finaleAge.reset();
    wasWrong = false;
    auroraEnergy = beam = rise = 0.f;
}

void EffectsDirector::step(const Snapshot& now, float dt)
{
    clock += dt;
    sparkPause = std::max(sparkPause - dt, 0.f);

    for (auto& call: calls)
        call.age += dt;

    for (auto& waiting: bursts)
        waiting.age += dt;

    std::erase_if(bursts,
                  [](const WaitingBurst& waiting)
                  { return waiting.age > burstMemory; });

    for (const auto& impact: now.events.impacts)
        throwSparks(impact);

    const auto& ringing = now.sound.stones;
    auto loudest = *std::max_element(ringing.begin(), ringing.end());
    auroraEnergy = approach(auroraEnergy, saturate(loudest), 4.f, dt);
    followPhase(now.progress, dt);
}

void EffectsDirector::followPhase(const Progress& progress, float dt)
{
    auto isFinale = progress.phase == Game::Phase::Finale;
    auto isWrong = progress.phase == Game::Phase::Wrong;

    if (isWrong && !wasWrong)
        hushed();

    wasWrong = isWrong;

    if (!isFinale && progress.phase != Game::Phase::FreePlay)
    {
        finaleAge.reset();
        beam = moveToward(beam, 0.f, dt);
        rise = 0.f;
        return;
    }

    if (!finaleAge)
    {
        finaleAge = 0.f;
        particles.startRise(landmarks.heartBase, 20.f);
    }

    *finaleAge += dt;
    beam = moveToward(beam, isFinale ? 1.f : beamInFreePlay, dt / beamRampSeconds);

    auto wanted = *finaleAge < riseHoldSeconds ? 1.f : riseInFreePlay;
    rise = moveToward(rise, wanted, dt / riseRampSeconds);
}

void EffectsDirector::throwSparks(const Impact& impact)
{
    constexpr auto hardSpeed = 1.6f;

    auto isRock = impact.body == Impact::Body::Rock && impact.other != Matter::Pip
                  && impact.other != Matter::Chime;

    if (!isRock || sparkPause > 0.f)
        return;

    if (impact.surface == Surface::Grass)
    {
        shakeOffLight(impact);
        return;
    }

    if (impact.surface != Surface::Stone || impact.speed < hardSpeed)
        return;

    sparkPause = 0.06f;
    burst({.position = impact.position,
           .spread = 2.f,
           .count = std::clamp((int) (7.f * impact.speed), 12, 40),
           .speed = std::min(impact.speed, 5.f),
           .colour = {1.f, 0.7f, 0.35f},
           .lifetime = 0.5f});
}

void EffectsDirector::shakeOffLight(const Impact& impact)
{
    constexpr auto softSpeed = 0.8f;
    constexpr auto noteLasts = 1.2f;
    constexpr auto noteReaches = 6.f;

    if (impact.speed < softSpeed)
        return;

    for (const auto& stone: stones())
    {
        const auto& call = calls[(std::size_t) (&stone - stones().data())];
        auto isStruck = call.strength >= 1.f && call.age < noteLasts;

        if (!isStruck || length(impact.position - stone.position) > noteReaches)
            continue;

        sparkPause = 0.03f;
        burst({.position = impact.position,
               .spread = 1.3f,
               .count = 14,
               .speed = 1.2f + impact.speed,
               .colour = stone.glyphColour * 0.7f,
               .lifetime = 0.7f});
        return;
    }
}

void EffectsDirector::hushed()
{
    // Each stone lets its light go: embers that drift off its carving.
    for (auto index = std::size_t {0}; index < calls.size(); ++index)
    {
        const auto& stone = stones()[index];
        auto out = landmarks.glyphs[index] - stone.position;
        out.y = 0.f;
        out = out * (1.f / std::max(length(out), 1e-3f));
        burst({.position = landmarks.glyphs[index] + out * 0.1f,
               .direction = out + Vec3 {0.f, 0.3f, 0.f},
               .spread = 1.4f,
               .count = 70,
               .speed = 1.6f,
               .colour = stone.glyphColour * 0.5f,
               .lifetime = 2.2f,
               .gravityScale = 0.06f});
    }

    calls = {};
}

void EffectsDirector::burst(const Particles::Burst& wanted)
{
    bursts.push_back({wanted});
}

void EffectsDirector::render(eacp::GPU::Frame& frame, const EffectsFrame& shown)
{
    if (!isAdded)
        return;

    showLights(shown);
    showHalos(shown);
    moveParticles(frame, shown);
}

void EffectsDirector::showLights(const EffectsFrame& shown)
{
    // Keeps the lights as bright on screen while the exposure falls.
    auto scale = tunedExposure / std::max(shown.exposure, 0.05f);
    lights.aurora.radiance = tuned.aurora * scale;
    lights.heartBeam.radiance = tuned.beam * scale;
    lights.pulses.radiance = tuned.pulses * scale;
    lights.halos.radiance = tuned.halos * scale;

    lights.setTime(std::max(clock - (1.f - shown.amount) * stepDelta, 0.f));
    lights.aurora.strength = shown.look.aurora;
    lights.aurora.energy = auroraEnergy;
    lights.heartBeam.intensity = beam;
}

void EffectsDirector::showHalos(const EffectsFrame& shown)
{
    auto halos = std::vector<FX::Halo> {};

    // Faint, or they would hide the carvings. The Heart's shines from its crown.
    for (auto index = 0; index < Layout::stoneCount; ++index)
        halos.push_back({.position = landmarks.glyphs[(std::size_t) index],
                         .colour = stoneOrHeart(index).glyphColour,
                         .intensity =
                             0.01f + 0.2f * shown.glows[(std::size_t) index],
                         .radius = 1.2f});

    halos.push_back({.position = landmarks.heartCrown,
                     .colour = warm,
                     .intensity = 0.04f + 0.9f * shown.glows[Layout::heartIndex]
                                  + 1.2f * beam,
                     .radius = 1.8f,
                     .clearance = 0.5f});
    halos.push_back({.position = shown.lantern,
                     .colour = lanternColour,
                     .intensity = 0.3f * shown.lanternFlicker,
                     .radius = 0.6f,
                     .clearance = 0.08f});

    if (shown.antennaBulb)
        halos.push_back({.position = *shown.antennaBulb,
                         .colour = lanternColour,
                         .intensity = 0.18f,
                         .radius = 0.3f,
                         .clearance = 0.05f});

    lights.halos.set(halos);
}

void EffectsDirector::moveParticles(eacp::GPU::Frame& frame,
                                    const EffectsFrame& shown)
{
    auto environment = Particles::Environment {};
    environment.fireflyAmount = shown.look.fireflies;
    environment.moteLight = shown.look.moteLight;
    environment.towardSun = shown.look.towardSun;
    environment.brightness = 1.f / std::max(shown.exposure, 0.05f);
    particles.setEnvironment(environment);
    particles.setRepeller(shown.pip + Vec3 {0.f, 0.5f, 0.f}, 1.6f);
    particles.setRise(rise);
    callFireflies();

    for (const auto& waiting: bursts)
        particles.burst(waiting.burst);

    bursts.clear();
    particles.simulate(frame, shown.seconds);
}

void EffectsDirector::callFireflies()
{
    auto attractors = std::array<Particles::Attractor, Layout::stoneCount> {};

    for (auto index = std::size_t {0}; index < calls.size(); ++index)
    {
        const auto& call = calls[index];
        auto left = 1.f - smoothstep(callHolds, callEnds, call.age);
        attractors[index] = {landmarks.strikePoints[index]
                                 + Vec3 {0.f, 0.6f, 0.f},
                             call.strength * left};
    }

    particles.setAttractors(attractors);
}
} // namespace Litho
