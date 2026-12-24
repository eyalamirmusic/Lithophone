#pragma once

#include "Textures.h"

// Finished materials, and patterns to copy: each makes a height field first,
// derives occlusion and wear from it, colours by those masks, then bakes.
namespace Litho::Kit
{
// Made for one tile per metre.
struct Granite
{
    int size = 1024;

    // Multiplies the mineral colours.
    Vec3 tint {1.f, 1.f, 1.f};

    // 0..1 each.
    float cracks = 0.6f;
    float moss = 0.5f;
    float lichen = 0.4f;
    std::uint32_t seed = 1;
};

MaterialSet makeGranite(const Granite& look = {});

// Made for one to three tiles per metre.
struct PaintedMetal
{
    int size = 1024;

    // Linear.
    Vec3 paint = srgb(0x1f7f86);
    Vec3 primer = srgb(0xb9a68a);
    Vec3 metal = srgb(0xa8a7a3);

    // 0..1: how much paint is gone.
    float wear = 0.35f;
    float scratches = 0.6f;
    float dirt = 0.4f;

    // Extra wear by place, such as tileEdges for boxes whose faces run uv0
    // from 0 to 1 (uvPerMetre 0). Empty for none.
    Field wearMask;
    std::uint32_t seed = 1;
};

MaterialSet makePaintedMetal(const PaintedMetal& look = {});

// Brushed along u. Made for two to six tiles per metre.
struct Brass
{
    int size = 1024;
    Vec3 metal = srgb(0xe3b964);

    // 0..1 each.
    float tarnish = 0.4f;
    float verdigris = 0.25f;
    std::uint32_t seed = 1;
};

MaterialSet makeBrass(const Brass& look = {});

// 1 along the tile's border falling to 0 over `width` tiles, roughened by
// noise.
Field tileEdges(int size, float width, std::uint32_t seed = 1);
} // namespace Litho::Kit
