#pragma once

#include "Maths.h"

// The ground as a pure function of position. It is smooth inside the rim and
// defined everywhere; meshes extend to Layout::terrainRadius.
namespace Litho
{
enum class Surface
{
    Grass,
    Stone,
    Pebbles,
    Water
};

float groundHeight(float x, float z);

// (x, groundHeight, z)
Vec3 groundPoint(float x, float z);

Vec3 groundNormal(float x, float z);

// 0 is level.
float slopeDegrees(float x, float z);

// Positive under the pool's surface, negative on dry land.
float waterDepth(float x, float z);

Surface surfaceAt(float x, float z);

// Masks in 0..1.

// 1 on the five stone pads.
float flagstoneMask(float x, float z);

// The worn trail round the stone ring and up from the player's start.
float pathMask(float x, float z);

// How much grass grows: 0 on pads, shore, water and rock, patchy elsewhere.
float grassDensity(float x, float z);
} // namespace Litho
