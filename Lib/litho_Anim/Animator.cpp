#include "Animator.h"

#include <utility>

namespace Litho::Anim
{
namespace
{
constexpr auto substepsPerSecond = 240.f;
constexpr auto mostSubsteps = 64;
constexpr auto teleportDistance = 1.5f;

// A hop's height over time, taking off and landing at full speed.
float arc(float start, float finish, float height, float time)
{
    auto u = saturate((time - start) / (finish - start));
    return 4.f * height * u * (1.f - u);
}
} // namespace

Animator::Animator(AnimatorSettings settingsToUse)
    : settings(std::move(settingsToUse))
    , random(settings.seed, 7)
    , gait(settings.ground)
    , face(random)
{
    eventList.reserve(16);
    reset({0.f, settings.ground(0.f, 0.f).height, 0.f}, 0.f);
}

void Animator::reset(const Vec3& position, float yawToUse)
{
    base = position;
    lastPosition = position;
    baseVelocity = {};
    smoothVelocity = {};
    travel = {};
    lastShift = {};
    acceleration = {};
    lunge = {};
    lungeVelocity = {};
    hop = 0.f;
    hopVelocity = 0.f;
    stepLag = 0.f;
    groundOffset = 0.f;
    inAir = false;
    physicsAir = false;
    airTime = 0.f;
    fallSpeed = 0.f;
    yaw = yawToUse;
    yawVelocity = 0.f;
    celebrateTime = 10.f;
    startleTime = 10.f;
    hopLeft = 0.f;
    reaction = {};
    strike = {};

    squash.reset(1.f);
    dip.reset();
    reachDrop.reset();
    lean.reset();
    weight.reset();
    dangle.reset();
    look.reset();
    cycleSwing = {};
    elbowBlend = 0.f;

    auto layers = makeLayers();
    arms[0].reset(layers.left.angles);
    arms[1].reset(layers.right.angles);
    hands[0] = {layers.left.inward, layers.left.wrist};
    hands[1] = {layers.right.inward, layers.right.wrist};

    gait.reset(position, yaw);
    antenna.reset(position + up, up);
    scarf.reset(position + up, {0.f, -1.f, 0.f});
    settle();
}

// Lets the chains hang before anything is seen.
void Animator::settle()
{
    auto input = Input {.position = base};

    for (auto count = 0; count < 240; ++count)
        step(input, 1.f / substepsPerSecond);

    compose();
    eventList.clear();
}

void Animator::update(const Input& input, float dt)
{
    eventList.clear();

    if (!(dt > 0.f))
        return;

    auto from = lastPosition.value_or(input.position);

    if (distance(from, input.position)
        > teleportDistance + 3.f * length(input.velocity) * dt)
    {
        reset(input.position, yaw);
        from = input.position;
    }

    // Terrain rises smoothly; anything quicker is a step to be eased over.
    if (input.grounded && !physicsAir)
    {
        auto rise = input.position.y - from.y;
        auto allowed = 1.5f * length(flat(input.velocity)) * dt + 0.004f;
        stepLag -= rise - std::clamp(rise, -allowed, allowed);
        stepLag = std::clamp(stepLag, -0.2f, 0.2f);
        from.y = input.position.y - std::clamp(rise, -allowed, allowed);
    }

    auto count = std::clamp(
        (int) std::ceil(dt * substepsPerSecond - 0.01f), 1, mostSubsteps);
    auto substep = std::min(dt / (float) count, 1.f / 120.f);

    for (auto index = 1; index <= count; ++index)
    {
        auto now = input;
        now.position = lerp(from, input.position, (float) index / (float) count);
        step(now, substep);
    }

    lastPosition = input.position;
    compose();
}

void Animator::step(const Input& input, float dt)
{
    clock += dt;
    celebrateTime += dt;
    startleTime += dt;

    updateMoods(dt);
    updateReaction(dt);
    updateStrike(input, dt);
    readGround(input, dt);
    updateFacing(input, dt);
    updateIdle(dt);
    updateGait(dt);
    updateSprings(dt);

    auto layers = makeLayers();
    fitPelvis(layers, dt);
    placeBody(layers, {});
    lastShift = strikeShift();
    placeBody(layers, lastShift);
    placeHead(input, layers, dt);
    placeArms(layers, dt);
    placeLegs(dt);
    placeChains(layers, dt);
    face.update(eyes(), {look.value.x * 1.2f, -look.value.y * 2.f}, dt);
}

void Animator::celebrate()
{
    auto before = reactionHop();
    celebrateTime = 0.f;
    hopLeft += before - reactionHop();
}

void Animator::startle()
{
    auto before = reactionHop();
    startleTime = 0.f;
    hopLeft += before - reactionHop();
    squash.velocity -= 3.f;
}

float Animator::reactionHop() const
{
    return arc(0.15f, 0.52f, 0.24f, celebrateTime)
           + arc(0.64f, 0.92f, 0.11f, celebrateTime)
           + arc(1.06f, 1.34f, 0.045f, celebrateTime)
           + arc(0.02f, 0.19f, 0.045f, startleTime) + hopLeft;
}

void Animator::updateReaction(float dt)
{
    auto time = celebrateTime;
    auto back = evaluate({{0.f, 0.f}, {0.08f, 1.f}, {0.15f, 0.f}}, time);
    auto cheer =
        evaluate({{0.08f, 0.f}, {0.22f, 1.f}, {1.6f, 1.f}, {2.05f, 0.f}}, time);
    auto crouch = evaluate({{0.f, 0.f},
                            {0.08f, 0.075f},
                            {0.14f, 0.f},
                            {0.50f, 0.f},
                            {0.56f, 0.040f},
                            {0.62f, 0.f},
                            {0.92f, 0.f},
                            {0.98f, 0.025f},
                            {1.04f, 0.f}},
                           time);
    auto flinch = evaluate(
        {{0.f, 0.f}, {0.05f, 1.f}, {0.22f, 0.65f}, {0.85f, 0.f}}, startleTime);

    constexpr auto rate = 45.f;
    reaction.back = approach(reaction.back, back, rate, dt);
    reaction.cheer = approach(reaction.cheer, cheer, rate, dt);
    reaction.crouch = approach(reaction.crouch, crouch, rate, dt);
    reaction.flinch = approach(reaction.flinch, flinch, rate, dt);
    hopLeft = approach(hopLeft, 0.f, 14.f, dt);
}

void Animator::setListening(const std::optional<Vec3>& point)
{
    listeningTo = point;
}

void Animator::setMood(Mood moodToUse)
{
    if (moodToUse != mood)
        face.blink();

    mood = moodToUse;
}

void Animator::addEvent(EventType type, const Vec3& position, float intensity)
{
    eventList.push_back({type, position, saturate(intensity)});
}

void Animator::updateMoods(float dt)
{
    auto wanted = std::array<float, moodCount> {};
    wanted[(int) mood] = 1.f;

    auto overlay = [&](Mood other, float amount)
    {
        for (auto& value: wanted)
            value *= 1.f - amount;

        wanted[(int) other] += amount;
    };

    if (strike.active)
        overlay(Mood::Focused, 1.f - smoothstep(0.25f, strikeDuration, strike.time));

    overlay(Mood::Sad,
            evaluate({{0.3f, 0.f}, {0.5f, 1.f}, {1.7f, 1.f}, {2.4f, 0.f}},
                     startleTime));
    overlay(Mood::Happy,
            evaluate({{0.f, 0.f}, {0.1f, 1.f}, {1.7f, 1.f}, {2.3f, 0.f}},
                     celebrateTime));

    for (auto index = 0; index < moodCount; ++index)
        moods[index] = approach(moods[index], wanted[index], 11.f, dt);

    listening = approach(listening, listeningTo ? 1.f : 0.f, 6.f, dt);
}

EyeShape Animator::eyes() const
{
    auto result = EyeShape {0.f, 0.f, 0.f, 0.f, 0.f, 0.f};

    for (auto index = 0; index < moodCount; ++index)
    {
        auto shape = eyesOf((Mood) index);
        result.width += shape.width * moods[index];
        result.height += shape.height * moods[index];
        result.tilt += shape.tilt * moods[index];
        result.rise += shape.rise * moods[index];
        result.glow += shape.glow * moods[index];
        result.lid += shape.lid * moods[index];
    }

    result.width += 0.16f * listening;
    result.height += 0.08f * listening;

    auto wide = evaluate({{0.f, 0.f}, {0.05f, 1.f}, {0.3f, 1.f}, {0.45f, 0.f}},
                         startleTime);
    return mix(result, startledEyes(), startleTime < 0.05f ? 1.f : wide);
}

void Animator::readGround(const Input& input, float dt)
{
    auto wasPhysicsAir = physicsAir;
    airTime = input.grounded ? 0.f : airTime + dt;

    if (input.grounded)
        physicsAir = false;
    else if (input.velocity.y > 1.f || airTime > 0.07f)
        physicsAir = true;

    if (physicsAir && !wasPhysicsAir)
    {
        fallSpeed = 0.f;

        if (input.velocity.y > 1.f)
        {
            addEvent(
                EventType::TakeOff, input.position, input.velocity.y * 0.2f);
            squash.velocity -= 5.f;
        }
    }

    if (physicsAir)
        fallSpeed = std::max(fallSpeed * std::exp(-4.f * dt), -input.velocity.y);

    if (wasPhysicsAir && !physicsAir)
    {
        addEvent(EventType::Landing, input.position, fallSpeed / 6.f);
        auto impact = std::min(fallSpeed, 6.f);
        dip.velocity -= impact * 0.85f;
        squash.velocity -= impact * 1.7f;
        dangle.velocity.x += impact * 0.7f;
    }

    auto surface = settings.ground(input.position.x, input.position.z).height;
    auto above = input.position.y - surface;

    if (!physicsAir)
    {
        auto offset = std::abs(above) > 0.03f ? above : 0.f;
        groundOffset = approach(groundOffset, offset, 25.f, dt);
        stepLag *= std::exp(-14.f * dt);
    }
    else
    {
        groundOffset = approach(groundOffset, 0.f, 8.f, dt);
        stepLag *= std::exp(-20.f * dt);
    }

    auto previousHop = hop;
    hop = reactionHop() + lunge.y;
    hopVelocity = (hop - previousHop) / dt;

    auto wasInAir = inAir;
    inAir = physicsAir || hop > 0.012f;

    if (wasInAir && !inAir && !wasPhysicsAir)
    {
        dip.velocity -= 1.1f;
        squash.velocity -= 3.2f;
    }

    auto falling = input.velocity.y + hopVelocity;
    auto height = std::max(physicsAir ? above + hop : hop, 0.f);
    auto pull = physicsAir ? 9.8f : 14.f;
    timeToLand = falling < 0.f ? (falling
                                  + std::sqrt(falling * falling + 2.f * pull * height))
                                     / pull
                               : 10.f;

    base = input.position + flat(lunge) + up * (hop + stepLag);
    baseVelocity = flat(input.velocity) + flat(lungeVelocity)
                   + up * (physicsAir ? input.velocity.y : hopVelocity);

    auto previous = smoothVelocity;
    smoothVelocity = approach(smoothVelocity, flat(baseVelocity), 18.f, dt);
    acceleration = (smoothVelocity - previous) * (1.f / dt);
}

void Animator::updateFacing(const Input& input, float dt)
{
    if (strike.active && strike.time < strikeImpactTime + 0.05f)
    {
        auto wanted = std::atan2(strike.direction.x, strike.direction.z);
        auto before = yaw;
        yaw = strike.fromYaw
              + angleDifference(strike.fromYaw, wanted)
                    * smoothstep(0.f, 0.17f, strike.time);
        yawVelocity = std::clamp(
            angleDifference(before, yaw) / dt, -settings.turnRate, settings.turnRate);
        return;
    }

    auto wanted = yaw;
    auto rate = settings.turnRateStanding;
    auto speed = length(flat(input.velocity));

    if (speed > 0.3f)
    {
        wanted = std::atan2(input.velocity.x, input.velocity.z);
        rate = lerp(rate, settings.turnRate, smoothstep(0.3f, 1.5f, speed));
    }
    else if (listeningTo || facingTo)
    {
        auto offset = flat((listeningTo ? *listeningTo : *facingTo) - input.position);

        if (length(offset) > 0.1f)
            wanted = std::atan2(offset.x, offset.z);
    }

    auto omega = twoPi * 2.6f;
    yawVelocity = (yawVelocity + angleDifference(yaw, wanted) * omega * omega * dt)
                  / (1.f + 1.7f * omega * dt + omega * omega * dt * dt);
    yawVelocity = std::clamp(yawVelocity, -rate, rate);
    yaw = std::remainder(yaw + yawVelocity * dt, twoPi);
}

void Animator::updateIdle(float dt)
{
    auto still = gait.movement() < 0.1f && !strike.active && !inAir;

    idle.fidgetTime += dt;
    idle.swayTimer -= dt;

    if (idle.swayTimer <= 0.f)
    {
        idle.swayTimer = random.range(2.8f, 6.f);
        idle.sway = idle.sway > 0.f ? random.range(-1.f, -0.4f)
                                    : random.range(0.4f, 1.f);
    }

    idle.glanceTimer -= dt;

    if (idle.glanceTimer <= 0.f)
    {
        idle.glancing = !idle.glancing;
        idle.glance = {};

        if (idle.glancing)
        {
            auto side = random.chance(0.5f) ? 1.f : -1.f;
            idle.glance = {side * random.range(0.3f, 0.85f), random.spread(0.22f)};

            if (random.chance(0.5f))
                face.blink();
        }

        idle.glanceTimer =
            idle.glancing ? random.range(0.7f, 1.9f) : random.range(1.8f, 5.f);
    }

    idle.fidgetTimer = still ? idle.fidgetTimer - dt : std::max(idle.fidgetTimer, 5.f);

    if (idle.fidgetTimer <= 0.f)
    {
        idle.fidgetTimer = random.range(11.f, 20.f);
        idle.fidgetTime = 0.f;
    }
}

void Animator::updateGait(float dt)
{
    auto input = GaitInput {.position = base,
                            .velocity = baseVelocity,
                            .yaw = yaw,
                            .yawVelocity = yawVelocity,
                            .airborne = inAir,
                            .timeToLand = timeToLand,
                            .groundOffset = groundOffset + (inAir ? 0.f : stepLag)};
    gait.touchedDown = {};
    gait.advance(input, dt);

    for (auto side: {Side::Left, Side::Right})
    {
        if (!gait.touchedDown[(int) side])
            continue;

        auto force = lerp(0.25f, 0.9f, saturate(gait.smoothedSpeed() / 4.8f));
        addEvent(side == Side::Left ? EventType::FootDownLeft
                                    : EventType::FootDownRight,
                 gait.contact(side),
                 force);
        squash.velocity -= 0.75f * force * gait.movement();
        dangle.velocity.x += 0.9f * force;
        dangle.velocity.z += 0.8f * force * sideSign(side);
    }

    // The smoothing below trails by about a fortieth of a second.
    auto stride = gait.stride();
    auto cycle = gait.cycle() + stride.frequency * 0.022f;
    auto middle = cycle - stride.duty * 0.5f;
    auto swing = Vec3 {std::cos(twoPi * cycle),
                       std::cos(twoPi * middle),
                       std::cos(2.f * twoPi * middle)};
    cycleSwing = approach(cycleSwing, swing * gait.movement(), 45.f, dt);
}

void Animator::updateSprings(float dt)
{
    auto air = physicsAir ? std::abs(baseVelocity.y) * 0.024f : hop * 0.35f;
    auto breath = (float) std::sin(clock * twoPi * 0.27) * 0.016f;
    squash.update(1.f + std::min(air, 0.11f) + breath, {5.2f, 0.34f}, dt);
    dip.update(0.f, {3.1f, 0.5f}, dt);

    auto push = clampedLength(acceleration * 0.013f + smoothVelocity * 0.030f, 0.42f);
    lean.update(push, {2.5f, 0.42f}, dt);

    auto still = 1.f - gait.movement();
    weight.update({idle.sway * still, 0.f, 0.f}, {0.75f, 0.85f}, dt);

    auto forward = dot(acceleration, forwardOf(yaw));
    auto left = dot(acceleration, leftOf(yaw));
    dangle.update({std::clamp(forward * 0.012f, -0.25f, 0.25f),
                   0.f,
                   std::clamp(left * 0.012f, -0.25f, 0.25f)},
                  {2.7f, 0.17f},
                  dt);
}

Vec3 Animator::worldPosition(Joint joint) const
{
    return transformPoint(worldMatrix(joint), {});
}

Vec3 Animator::malletHeadPosition() const
{
    return transformPoint(worldMatrix(Joint::Mallet),
                          {0.f, dimensions.malletHeadOffset, 0.f});
}

Vec3 Animator::malletFacePosition() const
{
    return transformPoint(
        worldMatrix(Joint::Mallet),
        {0.f, dimensions.malletHeadOffset, dimensions.malletHeadLength * 0.5f});
}
} // namespace Litho::Anim
