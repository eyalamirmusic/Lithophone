#include "PhysicsTestKit.h"

#include <algorithm>
#include <ctime>

using namespace PhysicsTests;

namespace
{
void addScene(World& world, std::vector<BodyId>& bodies)
{
    for (auto i = 0; i < 60; ++i)
    {
        auto angle = (float) i * 0.7f;
        auto ring = 2.f + (float) (i % 12);
        auto position = Vec3 {ring * std::cos(angle), 2.f, ring * std::sin(angle)};
        auto size = 0.06f + 0.14f * (float) (i % 7) / 6.f;
        bodies.push_back(world.addDynamic(
            rockHull(size, i), {position, {}}, rockDensity, rockTag));
    }

    for (auto i = 0; i < 5; ++i)
    {
        auto x = 0.12f * (float) i;
        auto chime = world.addDynamic(
            Shape::cylinder(0.02f, 0.5f), {{x, 5.f, 15.f}, {}}, 7800.f, 50u);
        world.addDistanceConstraint(
            chime, {x, 5.25f, 15.f}, {}, {x, 5.6f, 15.f}, 0.f, 0.35f);
        bodies.push_back(chime);
    }
}

float bumpyHeight(float x, float z)
{
    return 0.4f * std::sin(x * 0.4f) * std::cos(z * 0.35f);
}

std::vector<Pose> playScript()
{
    auto world = World(worldOn(bumpyHeight));
    auto bodies = std::vector<BodyId> {};
    addScene(world, bodies);
    auto& character = world.createCharacter(pip(), {0.f, 0.5f, 10.f});

    for (auto step = 0; step < 1200; ++step)
    {
        auto angle = (float) step * 0.01f;
        character.setMoveInput({4.8f * std::cos(angle), 0.f, -4.8f * std::sin(angle)});

        if (step % 200 == 100)
            character.jump();

        if (step % 300 == 299)
            world.applyRadialImpulse({}, 10.f, 4.f, 0.8f);

        world.step(dt);
    }

    auto poses = std::vector<Pose> {{character.position(), {}}};

    for (auto body: bodies)
        poses.push_back(world.pose(body));

    return poses;
}
} // namespace

auto tRockSettles = test("Physics/rockSettlesOnSlope") = []
{
    auto slope = slopeOf(12.f);
    auto world = World(worldOn([=](float x, float) { return x * slope; }));
    auto rock =
        world.addDynamic(rockHull(0.2f), {{2.f, 3.f, 1.f}, {}}, rockDensity, rockTag);

    run(world, 6.f);
    auto position = world.pose(rock).position;
    auto above = position.y - position.x * slope;
    std::printf("measured: rock rests %.3f m above the slope, moved %.2f m\n",
                above,
                position.x - 2.f);

    check(!world.isActive(rock));
    check(above > 0.08f && above < 0.23f);
};

auto tStack = test("Physics/stackStaysStable") = []
{
    auto world = World(flatWorld());
    auto boxes = std::vector<BodyId> {};

    for (auto i = 0; i < 4; ++i)
    {
        auto y = 0.15f + 0.3f * (float) i;
        boxes.push_back(world.addDynamic(
            Shape::box({0.2f, 0.15f, 0.2f}), {{0.f, y, 0.f}, {}}, rockDensity, rockTag));
    }

    run(world, 5.f);

    for (auto i = 0; i < 4; ++i)
    {
        auto position = world.pose(boxes[(std::size_t) i]).position;
        check(std::abs(position.x) < 0.01f && std::abs(position.z) < 0.01f);
        check(std::abs(position.y - 0.15f - 0.3f * (float) i) < 0.03f);
    }
};

auto tChime = test("Physics/chimeSwingsLikeAPendulum") = []
{
    auto world = World(flatWorld());
    auto rope = 1.f;
    auto height = 0.2f;
    auto anchor = Vec3 {0.f, 5.f, 0.f};
    auto pendulum = rope + height * 0.5f;
    auto angle = 0.12f;
    auto down = Vec3 {std::sin(angle), -std::cos(angle), 0.f};
    auto tilt = Quat::fromAxisAngle({0.f, 0.f, 1.f}, angle);

    auto chime = world.addDynamic(Shape::cylinder(0.02f, height),
                                  {anchor + down * pendulum, tilt},
                                  7800.f,
                                  50u);
    world.addDistanceConstraint(chime, anchor + down * rope, {}, anchor, 0.f, rope);

    auto firstCrossing = 0.f;
    auto lastCrossing = 0.f;
    auto crossings = 0;
    auto before = world.pose(chime).position.x;
    auto longest = 0.f;

    for (auto step = 1; step <= 1800; ++step)
    {
        world.step(dt);
        auto position = world.pose(chime).position;
        longest = std::max(longest, length(position - anchor));

        if (before > 0.f && position.x <= 0.f)
        {
            lastCrossing = (float) step * dt;
            firstCrossing = crossings == 0 ? lastCrossing : firstCrossing;
            ++crossings;
        }

        before = position.x;
    }

    check(crossings > 3);
    auto period = (lastCrossing - firstCrossing) / (float) (crossings - 1);
    auto ideal = 2.f * std::numbers::pi_v<float> * std::sqrt(pendulum / 9.81f);
    std::printf("measured: chime period %.3f s, ideal %.3f s\n", period, ideal);
    check(std::abs(period / ideal - 1.f) < 0.1f);
    check(longest < pendulum + 0.02f);
};

auto tPointConstraint = test("Physics/pointConstraintHoldsTheAnchor") = []
{
    auto world = World(flatWorld());
    auto body = world.addDynamic(
        Shape::cylinder(0.03f, 0.4f), {{0.f, 3.f, 0.f}, {}}, 7800.f, 50u);
    check(world.addPointConstraint(body, {0.f, 3.2f, 0.f}).valid());
    world.applyImpulse(body, {2.f, 0.f, 0.f}, {0.f, 2.8f, 0.f});
    run(world, 2.f);

    auto pose = world.pose(body);
    auto top = pose.position + pose.rotation * Vec3 {0.f, 0.2f, 0.f};
    check(length(top - Vec3 {0.f, 3.2f, 0.f}) < 0.02f);
};

auto tShock = test("Physics/shockWavePushesNearbyRocks") = []
{
    auto world = World(flatWorld());
    auto near = std::vector<BodyId> {};
    auto starts = std::vector<Vec3> {};

    for (auto i = 0; i < 6; ++i)
    {
        auto angle = (float) i * std::numbers::pi_v<float> / 3.f;
        auto place = Vec3 {2.f * std::cos(angle), 0.12f, 2.f * std::sin(angle)};
        near.push_back(
            world.addDynamic(rockHull(0.12f, i), {place, {}}, rockDensity, rockTag));
    }

    auto far =
        world.addDynamic(rockHull(0.12f), {{9.f, 0.12f, 0.f}, {}}, rockDensity, rockTag);
    run(world, 3.f);

    for (auto body: near)
    {
        check(!world.isActive(body));
        starts.push_back(world.pose(body).position);
    }

    auto farStart = world.pose(far).position;
    world.applyRadialImpulse({}, 6.f, 4.f, 0.8f);
    check(world.isActive(near[0]));
    run(world, 0.1f);
    auto lift = world.pose(near[0]).position.y - starts[0].y;
    run(world, 2.f);

    auto least = 100.f;

    for (auto i = std::size_t {0}; i < near.size(); ++i)
    {
        auto moved = world.pose(near[i]).position - starts[i];
        least = std::min(least, dot(moved, starts[i]) / length(starts[i]));
    }

    std::printf("measured: shock moved rocks at least %.2f m out, lift %.3f m\n",
                least,
                lift);
    check(least > 0.1f);
    check(lift > 0.02f);
    check(length(world.pose(far).position - farStart) < 1.0e-4f);
    check(!world.isActive(far));
};

auto tContacts = test("Physics/dropReportsOneContact") = []
{
    auto world = World(flatWorld());
    auto rock = world.addDynamic(Shape::sphere(0.1f),
                                 {{0.f, 1.1f, 0.f}, {}},
                                 rockDensity,
                                 rockTag,
                                 {0.8f, 0.f});
    auto reports = std::vector<Contact> {};

    for (auto step = 0; step < 360; ++step)
    {
        world.step(dt);

        for (auto& contact: world.contacts())
            reports.push_back(contact);
    }

    check(reports.size() == 1);

    if (reports.empty())
        return;

    auto& hit = reports.front();
    auto rockIsA = hit.bodyA == rock;
    auto fallSpeed = std::sqrt(2.f * 9.81f * 1.f);
    std::printf("measured: drop hit at %.2f m/s (ideal %.2f), impulse %.1f N s\n",
                hit.speed,
                fallSpeed,
                hit.impulse);
    check(std::abs(hit.speed / fallSpeed - 1.f) < 0.05f);
    check(std::abs(hit.impulse / (world.mass(rock) * hit.speed) - 1.f) < 0.02f);
    check((rockIsA ? hit.tagA : hit.tagB) == rockTag);
    check((rockIsA ? hit.tagB : hit.tagA) == groundTag);
    check(std::abs(hit.position.y) < 0.05f);
    check((rockIsA ? -hit.normal.y : hit.normal.y) > 0.99f);
};

auto tContactRate = test("Physics/rollingRockDoesNotSpam") = []
{
    auto slope = slopeOf(20.f);
    auto world = World(worldOn([=](float x, float) { return -x * slope; }));
    auto rock = world.addDynamic(rockHull(0.2f, 3),
                                 {{0.f, 0.25f, 0.f}, {}},
                                 rockDensity,
                                 rockTag);
    world.applyImpulse(rock, {150.f, 0.f, 0.f}, {0.f, 0.3f, 0.f});
    auto lastStep = -100;
    auto closest = 1000;
    auto count = 0;

    for (auto step = 0; step < 360; ++step)
    {
        world.step(dt);

        if (world.contacts().empty())
            continue;

        check(world.contacts().size() == 1);
        closest = std::min(closest, step - lastStep);
        lastStep = step;
        ++count;
    }

    std::printf("measured: tumbling rock gave %d contacts in 3 s\n", count);
    check(count > 1 && count < 50);
    check(closest >= 7);
};

auto tRaycast = test("Physics/raycastFindsTheGround") = []
{
    auto world = World(worldOn(bumpyHeight));
    auto stone = world.addStatic(
        Shape::box({0.5f, 1.f, 0.5f}), {{8.f, 1.f, 8.f}, {}}, stoneTag);

    for (auto i = 0; i < 20; ++i)
    {
        auto x = -6.f + 0.63f * (float) i;
        auto z = 3.f - 0.41f * (float) i;
        auto hit = world.raycast({x, 10.f, z}, {0.f, -2.f, 0.f}, 30.f);
        check(hit.has_value());

        if (!hit)
            return;

        check(std::abs(hit->position.y - bumpyHeight(x, z)) < 0.02f);
        check(std::abs(hit->distance - (10.f - hit->position.y)) < 1.0e-3f);
        check(hit->tag == groundTag && hit->normal.y > 0.9f);
    }

    auto side = world.raycast({5.f, 1.5f, 8.f}, {1.f, 0.f, 0.f}, 10.f);
    check(side && side->body == stone && side->tag == stoneTag);
    check(side && side->normal.x < -0.99f);
    check(!world.raycast({0.f, 5.f, 0.f}, {0.f, 1.f, 0.f}, 50.f));

    world.addDynamic(Shape::sphere(0.3f), {{0.f, 5.f, 0.f}, {}}, 1000.f, rockTag);
    auto any = world.raycast({0.f, 10.f, 0.f}, {0.f, -1.f, 0.f}, 30.f);
    auto fixed = world.raycast({0.f, 10.f, 0.f}, {0.f, -1.f, 0.f}, 30.f, true);
    check(any && any->tag == rockTag);
    check(fixed && fixed->tag == groundTag);
};

auto tDeterminism = test("Physics/sameStepsGiveSamePoses") = []
{
    auto first = playScript();
    auto second = playScript();
    check(first.size() == 66 && first.size() == second.size());

    for (auto i = std::size_t {0}; i < first.size(); ++i)
    {
        check(first[i].position == second[i].position);
        check(first[i].rotation == second[i].rotation);
    }
};

auto tCost = test("Physics/stepCost") = []
{
    auto world = World(worldOn(bumpyHeight));
    auto bodies = std::vector<BodyId> {};
    addScene(world, bodies);
    auto& character = world.createCharacter(pip(), {0.f, 0.5f, 10.f});
    run(world, 0.5f);

    auto worst = 0.0;
    auto total = 0.0;
    auto steps = 2400;

    for (auto step = 0; step < steps; ++step)
    {
        auto angle = (float) step * 0.01f;
        character.setMoveInput({4.8f * std::cos(angle), 0.f, -4.8f * std::sin(angle)});

        // Often enough that the rocks never sleep.
        if (step % 60 == 0)
            world.applyRadialImpulse({}, 20.f, 4.f, 0.8f);

        // Processor time, so that a busy machine does not count.
        auto start = std::clock();
        world.step(dt);
        auto spent = 1.0e6 * (double) (std::clock() - start) / CLOCKS_PER_SEC;
        worst = std::max(worst, spent);
        total += spent;
    }

    std::printf("measured: step costs %.0f us on average, %.0f us at worst\n",
                total / steps,
                worst);
    check(total / steps < 2000.0);
};
