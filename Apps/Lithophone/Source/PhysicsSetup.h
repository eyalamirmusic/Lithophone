#pragma once

#include "GameState.h"

#include <litho_Core/Layout.h>

#include <array>
#include <string>
#include <vector>

// What the world is made of, as far as physics cares. Level fills this in and
// Player simulates it.
namespace Litho
{
// The hull of the points, or where there are none a box centred on the pose.
struct ColliderShape
{
    std::vector<Vec3> hullPoints;
    Vec3 boxSize;
};

struct StaticCollider
{
    PhysicsTag tag;
    Pose pose;
    ColliderShape shape;
};

struct LooseRock
{
    // The node's name; the pose is the node's.
    std::string node;
    Pose pose;
    ColliderShape shape;

    // kg per cubic metre.
    float density = 2600.f;
};

// A tube on a stiff cord. The node's origin is the anchor, and both hang down its
// local -Y: the cord first, then the tube.
struct HangingChime
{
    std::string node;
    Vec3 anchor;
    float cordLength = 0.2f;
    float tubeLength = 0.5f;
    float tubeRadius = 0.014f;
    float mass = 0.4f;
};

// The polished place on a stone's front that the mallet goes for.
struct Boss
{
    Vec3 position;
    Vec3 normal;
};

using Bosses = std::array<Boss, Layout::stoneCount>;

struct PhysicsSetup
{
    std::vector<StaticCollider> solids;
    Bosses bosses;

    // In the order of the nodes rock.<n> and chime.<n>.
    std::vector<LooseRock> rocks;
    std::vector<HangingChime> chimes;
};
} // namespace Litho
