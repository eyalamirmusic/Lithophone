#pragma once

#include <litho_Core/Maths.h>

#include <EACPModels/EACPModels.h>

#include <cstdint>
#include <string>
#include <vector>

// The ground the game stands on: terrain, cliffs, pool bed, boulders and the
// far ridges. The water's surface is not here; the renderer draws it.
namespace Litho::World
{
struct Settings
{
    std::uint32_t seed = 1;

    // Below 0.75 textures are half size, below 0.4 a quarter. The meshes stay
    // the same: they are what physics expects.
    float detail = 1.f;
};

// A static rock, half buried.
struct Boulder
{
    // In the model.
    std::string node;

    Vec3 position;
    Quat rotation;

    // Relative to position and rotation.
    std::vector<Vec3> hullPoints;
    float radius = 0.f;
};

struct Content
{
    EACPModels::Model model;
    std::vector<Boulder> boulders;
};

Content build(const Settings& settings = {});
} // namespace Litho::World
