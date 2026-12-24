#pragma once

#include <litho_Kit/Kit.h>

#include <cstdint>

namespace Litho::World
{
// Metres one texture tile covers.
namespace TileSize
{
inline constexpr float meadow = 2.4f;
inline constexpr float shore = 1.7f;
inline constexpr float poolBed = 2.1f;
inline constexpr float pad = 2.2f;
inline constexpr float cliff = 4.f;
inline constexpr float boulder = 1.3f;
inline constexpr float backdrop = 26.f;
} // namespace TileSize

// Indices into the model's materials.
struct GroundMaterials
{
    int meadow = -1;
    int shore = -1;

    // The shore's textures with a film of water over them.
    int wetShore = -1;
    int poolBed = -1;
    int pad = -1;
    int cliff = -1;
    int boulder = -1;
    int backdrop = -1;
};

GroundMaterials
    addGroundMaterials(Kit::Model& model, std::uint32_t seed, float detail);
} // namespace Litho::World
