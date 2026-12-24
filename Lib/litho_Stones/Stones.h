#pragma once

#include <EACPModels/EACPModels.h>
#include <litho_Core/Layout.h>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

// The five singing stones, their pavements, the Heart and the loose rocks.
// Everything is in world space except hull points, which are local to the
// thing's own node.
namespace Litho::Stones
{
using EACPModels::Model;

struct Settings
{
    std::uint32_t seed = 1;

    // Pixels along a side of the stones' tiles, a power of two.
    int textureSize = 1024;

    // Per vertex of the singing stones and the Heart: most of the time they take.
    int occlusionRays = 40;
};

// Node "stone.<index>", placed at basePosition and turned by yaw about +Y; the
// carved front is the node's +Z side.
struct StoneDesc
{
    int index = 0;
    Vec3 basePosition;
    float yaw = 0.f;
    float height = 0.f;

    // The middle of the polished boss, on its surface.
    Vec3 strikePoint;
    Vec3 strikeNormal;

    Vec3 glyphCentre;
    float glyphRadius = 0.f;

    // Of an upright cylinder round basePosition that holds the stone's foot.
    float collisionRadius = 0.f;
    std::vector<Vec3> hullPoints;
};

// Node "heart".
struct HeartDesc
{
    int index = Layout::heartIndex;
    Vec3 basePosition;
    float yaw = 0.f;
    float height = 0.f;

    Vec3 glyphCentre;
    float glyphRadius = 0.f;

    // The middle of the crystals.
    Vec3 crownPosition;

    // The monolith without its plinth, which is a low disc of steps.
    float collisionRadius = 0.f;
    std::vector<Vec3> hullPoints;
    float plinthRadius = 0.f;
    float plinthHeight = 0.f;
};

// The node's scale is always 1, so position and rotation are the whole of it.
struct RockDesc
{
    std::string node;
    Vec3 position;
    Quat rotation;
    std::vector<Vec3> hullPoints;
    float radius = 0.f;

    // Kilograms per cubic metre.
    float density = 2600.f;
};

struct Content
{
    Model model;
    std::array<StoneDesc, Layout::stoneCount> stones;
    HeartDesc heart;
    std::vector<RockDesc> rocks;
};

Content build(const Settings& settings = {});
} // namespace Litho::Stones
