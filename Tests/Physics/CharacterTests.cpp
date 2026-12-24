#include "PhysicsTestKit.h"

#include <algorithm>

using namespace PhysicsTests;

namespace
{
constexpr auto runSpeed = 4.8f;
constexpr auto east = Vec3 {runSpeed, 0.f, 0.f};

float jumpHeight(World& world, Character& character)
{
    auto ground = character.position().y;
    auto highest = ground;
    character.jump();

    for (auto step = 0; step < 120; ++step)
    {
        world.step(dt);
        highest = std::max(highest, character.position().y);
    }

    return highest - ground;
}
} // namespace

auto tRun = test("Character/runsAndStops") = []
{
    auto world = World(flatWorld());
    auto& character = world.createCharacter(pip(), {0.f, 0.f, 0.f});
    run(world, 0.2f);
    check(character.grounded());
    check(character.groundTag() == groundTag);
    check(std::abs(character.position().y) < 0.01f);

    character.setMoveInput(east);
    auto rise = 0.f;

    while (length(character.velocity()) < runSpeed * 0.99f && rise < 1.f)
    {
        world.step(dt);
        rise += dt;
    }

    auto from = character.position().x;
    run(world, 1.f);
    auto speed = character.position().x - from;

    character.setMoveInput({});
    from = character.position().x;
    run(world, 0.5f);
    auto stop = character.position().x - from;
    std::printf("measured: run %.3f m/s after %.3f s, stops in %.3f m\n",
                speed,
                rise,
                stop);
    check(std::abs(speed - runSpeed) < 0.05f);
    check(rise < 0.15f);
    check(stop < 0.3f);
    check(length(character.velocity()) < 1.0e-3f);
};

auto tJump = test("Character/jumpApex") = []
{
    auto world = World(flatWorld());
    auto& character = world.createCharacter(pip(), {});
    run(world, 0.2f);

    auto standing = jumpHeight(world, character);
    check(character.grounded());
    character.setMoveInput(east);
    run(world, 0.3f);
    auto running = jumpHeight(world, character);
    std::printf("measured: jump apex %.3f m standing, %.3f m running\n",
                standing,
                running);
    check(std::abs(standing - 0.9f) < 0.09f);
    check(std::abs(running - 0.9f) < 0.09f);
};

auto tJumpTiming = test("Character/coyoteAndBuffer") = []
{
    auto world = World(flatWorld());
    world.addStatic(Shape::box({2.f, 1.f, 2.f}), {{0.f, 1.f, 0.f}, {}}, stoneTag);
    auto& character = world.createCharacter(pip(), {1.f, 2.f, 0.f});
    run(world, 0.2f);
    check(character.groundTag() == stoneTag);
    character.setMoveInput(east);

    while (character.grounded() && character.position().x < 5.f)
        world.step(dt);

    run(world, 0.05f);
    character.jump();
    world.step(dt);
    check(character.velocity().y > 4.f);

    character.setMoveInput({});

    while (character.position().y > 0.25f || character.velocity().y > 0.f)
        world.step(dt);

    check(!character.grounded());
    character.jump();
    auto highest = 0.f;

    for (auto step = 0; step < 60; ++step)
    {
        world.step(dt);
        highest = std::max(highest, character.position().y);
    }

    check(highest > 0.7f);

    run(world, 1.f);
    check(character.grounded());
    character.jump();
    run(world, 0.2f);
    character.jump();
    run(world, 0.2f);
    check(character.velocity().y < 0.f);
};

auto tGentleSlope = test("Character/walksUp25Degrees") = []
{
    auto world = World(rampWorld(25.f));
    auto& character = world.createCharacter(pip(), {-1.f, 0.f, 0.f});
    character.setMoveInput(east);
    run(world, 2.f);
    auto top = character.position();
    std::printf("measured: 25 degrees climbed to %.2f m in 2 s\n", top.y);
    check(top.y > 3.f);
    check(character.grounded());

    character.setMoveInput({});
    run(world, 0.5f);
    auto still = character.position();
    run(world, 2.f);
    auto creep = length(character.position() - still);
    check(creep < 0.005f);

    character.setMoveInput(east * -1.f);
    auto airborne = 0;

    for (auto step = 0; step < 120; ++step)
    {
        world.step(dt);
        airborne += character.grounded() ? 0 : 1;
    }

    std::printf("measured: creep %.4f m, airborne downhill steps %d\n",
                creep,
                airborne);
    check(airborne == 0);
};

auto tSteepSlope = test("Character/cannotClimb60Degrees") = []
{
    auto world = World(rampWorld(60.f));
    auto& character = world.createCharacter(pip(), {-1.f, 0.f, 0.f});
    character.setMoveInput(east);
    auto highest = 0.f;

    for (auto step = 0; step < 360; ++step)
    {
        if (step % 30 == 0 && step > 120)
            character.jump();

        world.step(dt);

        if (step < 120)
            highest = std::max(highest, character.position().y);
    }

    std::printf("measured: 60 degrees reached %.2f m, %.2f m with jumps\n",
                highest,
                character.position().y);
    check(highest < 0.3f);
    check(character.position().y < 1.2f);

    character.teleport({2.f, 2.f * slopeOf(60.f) + 0.1f, 0.f});
    character.setMoveInput({});
    run(world, 2.f);
    std::printf("measured: slid back to x %.2f, y %.2f\n",
                character.position().x,
                character.position().y);
    check(character.position().y < 0.2f);
};

auto tLedge = test("Character/stepsOntoLedge") = []
{
    auto world = World(flatWorld());
    world.addStatic(Shape::box({2.f, 0.1f, 2.f}), {{3.f, 0.1f, 0.f}, {}}, stoneTag);
    world.addStatic(Shape::box({2.f, 0.3f, 2.f}), {{-3.f, 0.3f, 0.f}, {}}, stoneTag);
    auto& character = world.createCharacter(pip(), {});
    character.setMoveInput(east);

    auto worstPop = 0.f;
    auto drawn = character.smoothedPosition().y;

    for (auto step = 0; step < 60; ++step)
    {
        world.step(dt);
        auto next = character.smoothedPosition().y;
        worstPop = std::max(worstPop, std::abs(next - drawn));
        drawn = next;
    }

    auto top = character.position();
    std::printf("measured: ledge y %.3f at x %.2f, largest drawn rise %.3f m\n",
                top.y,
                top.x,
                worstPop);
    check(std::abs(top.y - 0.2f) < 0.02f);
    check(top.x > 1.5f);
    check(character.groundTag() == stoneTag);
    check(worstPop < 0.05f);

    character.teleport({});
    character.setMoveInput({1.f, 0.f, 0.f});
    run(world, 2.f);
    check(std::abs(character.position().y - 0.2f) < 0.02f);

    character.teleport({});
    character.setMoveInput(east * -1.f);
    run(world, 1.f);
    check(character.position().y < 0.05f);
};

auto tWallSlide = test("Character/slidesAlongWalls") = []
{
    auto world = World(flatWorld());
    world.addStatic(
        Shape::box({0.5f, 2.f, 20.f}), {{1.5f, 2.f, 0.f}, {}}, stoneTag);
    auto& character = world.createCharacter(pip(), {});
    character.setMoveInput({3.4f, 0.f, 3.4f});
    run(world, 2.f);
    auto position = character.position();
    std::printf("measured: slid %.2f m along a wall in 2 s\n", position.z);
    check(position.x < 0.8f);
    check(position.z > 5.5f);
};

auto tRough = test("Character/keepsSpeedOnRoughGround") = []
{
    auto world = World(worldOn(
        [](float x, float z)
        { return 0.12f * std::sin(x * 1.7f) + 0.08f * std::sin(z * 2.3f + x); }));
    auto& character = world.createCharacter(pip(), {-15.f, 0.2f, 0.f});
    run(world, 0.3f);
    character.setMoveInput(east);
    run(world, 0.3f);
    auto from = character.position().x;
    auto airborne = 0;

    for (auto step = 0; step < 480; ++step)
    {
        world.step(dt);
        airborne += character.grounded() ? 0 : 1;
    }

    auto speed = (character.position().x - from) / 4.f;
    std::printf("measured: %.2f m/s over rough ground, airborne steps %d\n",
                speed,
                airborne);
    check(speed > 4.4f);
    check(airborne < 10);
};

auto tPush = test("Character/pushesRocks") = []
{
    auto world = World(flatWorld());
    auto& character = world.createCharacter(pip(), {});
    auto big = world.addDynamic(
        rockHull(0.15f), {{1.5f, 0.13f, 0.f}, {}}, rockDensity, rockTag);
    auto small = world.addDynamic(
        rockHull(0.07f), {{1.5f, 0.06f, 8.f}, {}}, rockDensity, rockTag);
    run(world, 1.5f);
    character.setMoveInput(east);

    auto hits = 0;
    auto hardest = 0.f;

    for (auto step = 0; step < 90; ++step)
    {
        world.step(dt);

        for (auto& contact: world.contacts())
        {
            if (contact.tagA != pipTag)
                continue;

            ++hits;
            hardest = std::max(hardest, contact.speed);
            check(contact.bodyB == big && contact.tagB == rockTag);
        }
    }

    auto pushed = world.pose(big).position.x - 1.5f;
    std::printf("measured: %.0f kg rock pushed %.2f m, %d hits up to %.1f m/s\n",
                world.mass(big),
                pushed,
                hits,
                hardest);
    check(pushed > 0.3f);
    check(hits > 0);

    character.teleport({0.f, 0.f, 8.f});
    auto highest = 0.f;
    auto fastest = 0.f;

    for (auto step = 0; step < 90; ++step)
    {
        world.step(dt);
        highest = std::max(highest, world.pose(small).position.y);
        fastest = std::max(fastest, length(world.linearVelocity(small)));
    }

    std::printf("measured: %.1f kg rock kicked %.2f m, %.2f m high, %.1f m/s\n",
                world.mass(small),
                world.pose(small).position.x - 1.5f,
                highest,
                fastest);
    check(world.pose(small).position.x > 2.5f);
    check(fastest < 12.f);
};

auto tStand = test("Character/standsOnStones") = []
{
    auto world = World(flatWorld());
    world.addStatic(Shape::cylinder(0.6f, 1.f), {{0.f, 0.5f, 0.f}, {}}, stoneTag);
    auto& character = world.createCharacter(pip(), {0.f, 1.5f, 0.f});
    run(world, 1.f);
    check(character.grounded());
    check(std::abs(character.position().y - 1.f) < 0.02f);
    check(character.groundTag() == stoneTag);
    check(character.groundNormal().y > 0.99f);

    character.teleport({-3.f, 0.f, 0.f});
    character.setMoveInput(east);
    run(world, 1.5f);
    check(character.position().x < -0.7f);
};
