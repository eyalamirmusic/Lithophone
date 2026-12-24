#pragma once

#include <EACPModels/EACPModels.h>

#include <litho_Core/Maths.h>

#include <cstdint>
#include <string>
#include <vector>

// Everything that grows, in world space, plus the chime tree. Materials whose
// names end in `.sway` hold (sway, phase) in uv1.
namespace Litho::Flora
{
using EACPModels::Model;

struct Settings
{
    std::uint32_t seed = 1;

    // Scales how many of everything but the tree there are; 1 is the full
    // budget.
    float density = 1.f;

    // Pixels along a side of the tree's bark, a power of two.
    int barkTextureSize = 1024;
};

// The trunk, for a collider.
struct TreeDesc
{
    Vec3 base;
    float trunkRadius = 0.f;
    float height = 0.f;
};

// Hangs from `anchor`, its node's origin: a cord down local -Y, then the tube.
struct ChimeDesc
{
    std::string node;

    // In the world, on the tree's branch.
    Vec3 anchor;
    float cordLength = 0.f;
    float tubeLength = 0.f;
    float tubeRadius = 0.f;
    float mass = 0.f;

    // 0 for the longest and lowest to 1 for the shortest.
    float pitch = 0.f;
};

struct Content
{
    Model model;
    TreeDesc tree;
    std::vector<ChimeDesc> chimes;
};

Content build(const Settings& settings = {});
} // namespace Litho::Flora
