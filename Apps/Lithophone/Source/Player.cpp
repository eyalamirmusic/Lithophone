#include "Player.h"

#include "PhysicsGround.h"
#include "Step.h"

#include <litho_Core/Layout.h>

#include <algorithm>
#include <chrono>
#include <cmath>

namespace Litho
{
namespace
{
constexpr auto swingDuration = 0.42f;
constexpr auto swingSlowdown = 0.3f;

// The animation says when a strike lands; this is for when it never does.
constexpr auto latestLanding = PipAnimator::strikeImpactTime + 0.06f;

// How long a press waits for its moment.
constexpr auto pressMemory = 0.15f;

// How far ahead Pip hits the ground.
constexpr auto groundStrikeDistance = 0.5f;

// The shock of a strike, in the terms of World::applyRadialImpulse. The rocks lie
// from 2.5 m round a stone: they hop in place more than they fly.
constexpr auto stoneShock = 4.4f;
constexpr auto stoneShockRadius = 5.8f;
constexpr auto groundShock = 2.f;
constexpr auto groundShockRadius = 3.5f;
constexpr auto shockLift = 2.2f;

// Chimes hang free, so they feel a strike from much further than rocks do.
constexpr auto chimeShake = 2.4f;
constexpr auto chimeShakeRadius = 24.f;

constexpr auto deepEnoughToWade = 0.05f;

Vec2 flat(const Vec3& vector)
{
    return {vector.x, vector.z};
}

// Stones stand too far apart for two to be in reach.
int stoneInReach(const Bosses& bosses, const Vec3& from)
{
    for (const auto& stone: stones())
    {
        // As far in front of a stone as Pip::strikeReach is from its centre.
        auto boss = flat(bosses[(std::size_t) stone.index].position);
        auto reach = Pip::strikeReach - length(boss - flat(stone.position));

        if (length(boss - flat(from)) <= reach)
            return stone.index;
    }

    return -1;
}

// Where the mallet can get at a boss without going through its stone.
bool isInFrontOf(const Boss& boss, const Vec3& from)
{
    auto away = flat(from - boss.position);
    return dot(away, flat(boss.normal)) > 0.25f * length(away);
}

std::uint32_t tagOf(Matter matter, std::size_t index)
{
    return PhysicsTag {matter, (int) index}.packed();
}

Physics::Pose toPhysics(const Pose& pose)
{
    return {pose.position, pose.rotation};
}

Physics::Shape toPhysics(const ColliderShape& shape)
{
    if (!shape.hullPoints.empty())
        return Physics::Shape::convexHull(shape.hullPoints);

    auto half = shape.boxSize * 0.5f;
    auto thinnest = std::min({half.x, half.y, half.z});
    return Physics::Shape::box(half, std::min(0.02f, 0.3f * thinnest));
}

float radiusOf(float mass, float density)
{
    return std::cbrt(3.f * mass / (4.f * pi * density));
}

Vec3 hangingPoint(const HangingChime& chime)
{
    auto down = chime.cordLength + 0.5f * chime.tubeLength;
    return chime.anchor - Vec3 {0.f, down, 0.f};
}

Physics::CharacterSettings pipSettings()
{
    auto settings = Physics::CharacterSettings {};
    settings.radius = Pip::capsuleRadius;
    settings.height = Pip::height;
    settings.jumpApex = Pip::jumpApex;
    settings.tag = tagOf(Matter::Pip, 0);
    return settings;
}

// Takes away the part of a velocity that leads out of the playable area, and
// brings back whoever is past its edge.
Vec2 keptInside(const Vec2& position, const Vec2& velocity)
{
    constexpr auto firmness = 6.f;

    auto out = length(position);

    if (out < 1.f)
        return velocity;

    auto outward = position * (1.f / out);
    auto allowed = (Layout::playableRadius - out) * firmness;
    auto excess = std::max(dot(velocity, outward) - allowed, 0.f);
    return velocity - outward * excess;
}

// Quiet enough to leave out: rocks that settle, a chime that leans on another.
bool isAudible(const Impact& impact)
{
    if (impact.body == Impact::Body::Chime)
        return impact.speed > 0.25f;

    if (impact.other == Matter::Pip)
        return impact.speed > 0.6f;

    return impact.speed > 0.55f && impact.impulse > 0.4f;
}
} // namespace

Player::Player(const PhysicsSetup& setupToUse, bool reports)
    : setup(setupToUse)
{
    if (reports)
        report = std::make_unique<PhysicsReport>();

    letRocksSettle();
    reset();
}

Player::~Player()
{
    if (report != nullptr)
        report->print(*world, startingRocks, currentRocks);
}

// So that every game starts with the rocks at rest and with the same poses.
void Player::letRocksSettle()
{
    constexpr auto settlingSteps = 3 * stepsPerSecond;

    buildWorld();

    for (auto step = 0; step < settlingSteps; ++step)
        world->step(stepDelta);

    readPoses();
    startingRocks = currentRocks;

    for (auto index = std::size_t {0}; index < setup.rocks.size(); ++index)
        setup.rocks[index].pose = startingRocks[index];
}

void Player::reset()
{
    buildWorld();
    readPoses();

    state = {};
    state.position = Layout::playerStart();
    state.yaw = Layout::playerStartYaw;
    state.surface = surfaceAt(state.position.x, state.position.z);
    character = &world->createCharacter(pipSettings(), state.position);

    happened = {};
    strikeWanted = 0.f;
    cooldown = 0.f;
    footGap = 0.f;
    isWading = false;
    aim = {};
    animator.reset(state.position, state.yaw);
    state.pose = animator.pose();
}

void Player::buildWorld()
{
    auto settings = Physics::WorldSettings {};
    settings.ground = physicsGround();
    settings.groundTag = tagOf(Matter::Ground, 0);
    settings.contactInterval = 0.1f;

    character = nullptr;
    world = std::make_unique<Physics::World>(settings);
    rockBodies.clear();
    chimeBodies.clear();
    rockRadii.clear();

    for (const auto& solid: setup.solids)
        world->addStatic(
            toPhysics(solid.shape), toPhysics(solid.pose), solid.tag.packed());

    for (const auto& rock: setup.rocks)
    {
        auto body = world->addDynamic(toPhysics(rock.shape),
                                      toPhysics(rock.pose),
                                      rock.density,
                                      tagOf(Matter::Rock, rockBodies.size()),
                                      {.friction = 0.75f, .restitution = 0.18f},
                                      {.linear = 0.08f, .angular = 0.6f});
        rockBodies.push_back(body);
        rockRadii.push_back(radiusOf(world->mass(body), rock.density));
    }

    for (const auto& chime: setup.chimes)
    {
        auto section = pi * chime.tubeRadius * chime.tubeRadius;
        auto rounding = std::min(0.005f, 0.4f * chime.tubeRadius);
        auto body = world->addDynamic(
            Physics::Shape::cylinder(chime.tubeRadius, chime.tubeLength, rounding),
            {hangingPoint(chime), {}},
            chime.mass / (section * chime.tubeLength),
            tagOf(Matter::Chime, chimeBodies.size()),
            {.friction = 0.2f, .restitution = 0.55f},
            {.linear = 0.12f, .angular = 0.35f});
        world->addPointConstraint(body, chime.anchor);
        chimeBodies.push_back(body);
    }
}

void Player::readPoses()
{
    currentRocks.clear();
    currentChimes.clear();

    for (auto body: rockBodies)
    {
        auto pose = world->pose(body);
        currentRocks.push_back({pose.position, pose.rotation});
    }

    for (auto index = std::size_t {0}; index < chimeBodies.size(); ++index)
        currentChimes.push_back(
            {setup.chimes[index].anchor, world->pose(chimeBodies[index]).rotation});
}

void Player::step(const Controls& controls, float cameraYaw, float dt)
{
    happened = {};
    strikeWanted = controls.strike ? pressMemory : strikeWanted - dt;

    swing(dt);
    run(controls, cameraYaw);
    simulate(dt);
    readPoses();
    readPip(dt);
    wade();
    animate(dt);
    collectImpacts();
}

void Player::run(const Controls& controls, float cameraYaw)
{
    auto forward = Vec2 {std::sin(cameraYaw), std::cos(cameraYaw)};
    auto right = Vec2 {-forward.y, forward.x};
    auto wanted = right * controls.move.x + forward * controls.move.y;
    auto push = length(wanted);

    if (push > 1.f)
        wanted = wanted * (1.f / push);

    auto depth = waterDepth(state.position.x, state.position.z);
    auto speed = Pip::runSpeed * (1.f - 0.34f * smoothstep(0.02f, 0.1f, depth));

    if (state.isSwinging())
        speed *= swingSlowdown;

    auto velocity = keptInside(flat(state.position), wanted * speed);
    character->setMoveInput({velocity.x, 0.f, velocity.y});

    if (controls.jump)
        character->jump();
}

void Player::simulate(float dt)
{
    if (report == nullptr)
    {
        world->step(dt);
        return;
    }

    auto began = std::chrono::steady_clock::now();
    world->step(dt);
    auto took = std::chrono::steady_clock::now() - began;
    report->stepped(std::chrono::duration<double, std::milli>(took).count());
}

void Player::readPip(float dt)
{
    state.velocity = character->velocity();
    state.isGrounded = character->grounded();
    state.position = character->smoothedPosition();

    auto feet = character->position();
    auto standsOn = PhysicsTag::from(character->groundTag()).matter;
    auto isOnGround = state.isGrounded && standsOn == Matter::Ground;

    // The capsule rides a little above a slope; the feet should not.
    auto gap = isOnGround ? feet.y - groundHeight(feet.x, feet.z) : 0.f;
    footGap = approach(footGap, std::clamp(gap, -0.06f, 0.06f), 25.f, dt);
    state.position.y -= footGap;
    state.surface = state.isGrounded && !isOnGround
                        ? Surface::Stone
                        : surfaceAt(feet.x, feet.z);
}

void Player::wade()
{
    const auto& position = state.position;
    auto depth = waterDepth(position.x, position.z);
    auto wasWading = isWading;
    isWading = depth > deepEnoughToWade && position.y < Layout::waterLevel;

    if (isWading)
        happened.wading = Wading {
            .position = {position.x, Layout::waterLevel, position.z},
            .velocity = state.velocity,
            .depth = depth,
            .entered = !wasWading,
        };
}

void Player::swing(float dt)
{
    cooldown -= dt;

    if (state.isSwinging())
    {
        state.swingTime += dt;

        if (state.swingTime >= swingDuration)
            state.swingTime = -1.f;
    }

    if (strikeWanted > 0.f && cooldown <= 0.f && !state.isSwinging())
    {
        strikeWanted = 0.f;
        cooldown = Pip::strikeCooldown;
        state.swingTime = 0.f;
        aim = aimStrike();
        animator.strike(aim->position);
        happened.swingBegan = true;
    }
}

// What the mallet will hit from where Pip will be when it lands.
Strike Player::aimStrike() const
{
    constexpr auto travelTime = PipAnimator::strikeImpactTime * swingSlowdown;

    auto there = state.position
                 + Vec3 {state.velocity.x, 0.f, state.velocity.z} * travelTime;
    auto strike = Strike {.stone = stoneInReach(setup.bosses, there)};

    if (strike.stone >= 0)
    {
        const auto& boss = setup.bosses[(std::size_t) strike.stone];
        strike.position = boss.position;
        strike.surface = Surface::Stone;

        if (isInFrontOf(boss, there))
            return strike;

        // From the side or the back, whatever part of the stone is nearest.
        const auto& stone = stones()[(std::size_t) strike.stone].position;
        auto lift = std::max(there.y - stone.y, 0.f);
        auto from = Vec3 {there.x, boss.position.y + lift, there.z};
        auto toStone = Vec3 {stone.x - there.x, 0.f, stone.z - there.z};
        auto away = std::max(length(toStone), 1e-3f);
        auto hit = world->raycast(from, toStone, away, true);
        strike.position = hit ? hit->position : from + toStone * 0.6f;
        return strike;
    }

    strike.position =
        groundPoint(there.x + groundStrikeDistance * std::sin(state.yaw),
                    there.z + groundStrikeDistance * std::cos(state.yaw));
    strike.surface = surfaceAt(strike.position.x, strike.position.z);

    if (strike.surface == Surface::Water)
        strike.position.y = Layout::waterLevel;

    return strike;
}

void Player::landStrike()
{
    happened.strike = aim;
    happened.strike->position = state.pose.malletFace;
    aim = {};
    shake(*happened.strike);
}

// The shock runs through the ground, from the foot of whatever was struck.
void Player::shake(const Strike& strike)
{
    auto hitsStone = strike.stone >= 0;
    auto centre = groundPoint(strike.position.x, strike.position.z);
    world->applyRadialImpulse(centre,
                              hitsStone ? stoneShockRadius : groundShockRadius,
                              strike.strength * (hitsStone ? stoneShock : groundShock),
                              shockLift);

    auto push = strike.strength * chimeShake * (hitsStone ? 1.f : 1.f / 3.f);

    for (auto body: chimeBodies)
    {
        auto middle = world->pose(body).position;
        auto away = flat(middle - centre);
        auto distance = std::max(length(away), 0.1f);
        auto falloff = saturate(1.f - distance / chimeShakeRadius);
        auto impulse =
            away * (world->mass(body) * push * falloff * falloff / distance);
        world->applyImpulse(body, {impulse.x, 0.f, impulse.y}, middle);
    }
}

// The animation decides where he faces, when his feet touch and when strikes land.
void Player::animate(float dt)
{
    // The fall at which a landing is as hard as it gets.
    constexpr auto hardestFall = 6.f;

    animator.step(state, dt);
    state.pose = animator.pose();
    state.yaw = state.pose.facingYaw;
    happened.footfalls = animator.footfalls();

    for (const auto& footfall: happened.footfalls)
    {
        if (footfall.kind == Footfall::Kind::TakeOff)
            happened.jumped = true;
        else if (footfall.kind == Footfall::Kind::Landing)
            happened.landed = footfall.intensity * hardestFall;
    }

    if (aim && (animator.strikeLanded() || state.swingTime > latestLanding))
        landStrike();
}

void Player::collectImpacts()
{
    auto radiusOfRock = [&](const PhysicsTag& tag)
    { return tag.matter == Matter::Rock ? rockRadii[(std::size_t) tag.index] : 0.f; };

    for (const auto& contact: world->contacts())
    {
        auto body = PhysicsTag::from(contact.tagA);
        auto other = PhysicsTag::from(contact.tagB);

        // A chime is the one that rings, and then a rock.
        auto rank = [](const PhysicsTag& tag)
        {
            return tag.matter == Matter::Chime  ? 2
                   : tag.matter == Matter::Rock ? 1
                                                : 0;
        };

        if (rank(other) > rank(body))
            std::swap(body, other);

        if (rank(body) == 0)
            continue;

        auto impact = Impact {};
        impact.body = body.matter == Matter::Chime ? Impact::Body::Chime
                                                   : Impact::Body::Rock;
        impact.index = body.index;
        impact.position = contact.position;
        impact.speed = contact.speed;
        impact.impulse = contact.impulse;
        impact.radius = radiusOfRock(body);
        impact.other = other.matter;
        impact.otherIndex = other.index;
        impact.otherRadius = radiusOfRock(other);
        impact.surface = other.matter == Matter::Ground
                             ? surfaceAt(contact.position.x, contact.position.z)
                             : Surface::Stone;

        if (!isAudible(impact))
            continue;

        happened.impacts.push_back(impact);

        if (report != nullptr)
            report->hit(impact);
    }
}
} // namespace Litho
