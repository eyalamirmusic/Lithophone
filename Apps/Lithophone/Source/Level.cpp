#include "Level.h"

#include <litho_Character/Character.h>
#include <litho_Core/Layout.h>
#include <litho_Flora/Flora.h>
#include <litho_Stones/Stones.h>
#include <litho_World/World.h>

#include <utility>

// Integration point: every make... function here takes in a content module's model
// and what it says of its parts. Node and material names are docs/design.md's.
namespace Litho
{
namespace
{
using EACPModels::Model;

Quat yawed(float yaw)
{
    return Quat::fromAxisAngle({0.f, 1.f, 0.f}, yaw);
}

// The place stays the same whatever the melody.
Model makeGround(PhysicsSetup& setup)
{
    auto world = World::build({});
    auto index = 0;

    for (auto& boulder: world.boulders)
        setup.solids.push_back({{Matter::Boulder, index++},
                                {boulder.position, boulder.rotation},
                                {std::move(boulder.hullPoints), {}}});

    return std::move(world.model);
}

// The corners of an upright drum that stands on the origin.
std::vector<Vec3> drumHull(float radius, float height)
{
    constexpr auto sides = 24;

    auto points = std::vector<Vec3> {};

    for (auto side = 0; side < sides; ++side)
    {
        auto azimuth = twoPi * (float) side / sides;
        points.push_back(fromAzimuth(azimuth, radius, 0.f));
        points.push_back(fromAzimuth(azimuth, radius, height));
    }

    return points;
}

// The stones, the Heart and the loose rocks; as the ground, the same whatever the
// melody.
Model makeInstruments(PhysicsSetup& setup,
                      Landmarks& marks,
                      std::vector<Camera::Obstacle>& obstacles)
{
    auto content = Stones::build({});

    for (auto& stone: content.stones)
    {
        auto index = (std::size_t) stone.index;
        setup.solids.push_back({{Matter::Stone, stone.index},
                                {stone.basePosition, yawed(stone.yaw)},
                                {std::move(stone.hullPoints), {}}});
        setup.bosses[index] = {stone.strikePoint, stone.strikeNormal};
        marks.glyphs[index] = stone.glyphCentre;
        marks.strikePoints[index] = stone.strikePoint;
        obstacles.push_back(
            {stone.basePosition, stone.collisionRadius, stone.height});
    }

    auto& heart = content.heart;
    auto heartPose = Pose {heart.basePosition, yawed(heart.yaw)};
    setup.solids.push_back(
        {{Matter::Heart}, heartPose, {std::move(heart.hullPoints), {}}});
    setup.solids.push_back(
        {{Matter::Heart},
         heartPose,
         {drumHull(heart.plinthRadius, heart.plinthHeight), {}}});
    obstacles.push_back({heart.basePosition, heart.collisionRadius, heart.height});
    obstacles.push_back({heart.basePosition, heart.plinthRadius, heart.plinthHeight});

    // The carvings go all the way round: this is the side of the player's start.
    marks.glyphs[Layout::heartIndex] =
        heart.glyphCentre + Vec3 {0.f, 0.f, heart.collisionRadius};
    marks.heartBase = heart.basePosition;
    marks.heartCrown = heart.crownPosition;

    for (auto& rock: content.rocks)
        setup.rocks.push_back({.node = rock.node,
                               .pose = {rock.position, rock.rotation},
                               .shape = {std::move(rock.hullPoints), {}},
                               .density = rock.density});

    return std::move(content.model);
}

Model makePip()
{
    return Character::build(Character::Settings {}).model;
}

// The trunk alone: the limbs are out of Pip's reach.
StaticCollider trunkOf(const Flora::TreeDesc& tree)
{
    constexpr auto sides = 12;
    constexpr auto trunkShare = 0.6f;

    auto trunk = StaticCollider {{Matter::ChimeTree}, {tree.base, {}}, {}};

    for (auto side = 0; side < sides; ++side)
        for (auto height: {-0.3f, trunkShare * tree.height})
            trunk.shape.hullPoints.push_back(fromAzimuth(
                twoPi * (float) side / (float) sides, tree.trunkRadius, height));

    return trunk;
}

// Everything that grows, and the chimes in their tree: the same whatever the
// melody.
Model makePlants(float density, PhysicsSetup& setup)
{
    auto plants = Flora::build({.density = density});
    setup.solids.push_back(trunkOf(plants.tree));

    for (const auto& chime: plants.chimes)
        setup.chimes.push_back({.node = chime.node,
                                .anchor = chime.anchor,
                                .cordLength = chime.cordLength,
                                .tubeLength = chime.tubeLength,
                                .tubeRadius = chime.tubeRadius,
                                .mass = chime.mass});

    return std::move(plants.model);
}
} // namespace

Level::Level(Render::Quality quality, std::optional<float> plantDensity)
{
    assembled.add(makeGround(setup));
    assembled.add(makeInstruments(setup, marks, obstacles));
    assembled.add(makePip());
    auto density = quality == Render::Quality::High     ? 1.f
                   : quality == Render::Quality::Medium ? 0.8f
                                                        : 0.55f;
    assembled.add(makePlants(plantDensity.value_or(density), setup));
    assembled.upload();
}
} // namespace Litho
