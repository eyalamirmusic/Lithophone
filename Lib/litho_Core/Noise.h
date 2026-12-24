#pragma once

#include "Maths.h"

#include <cstdint>

// The 2 and 3 in the names are the dimensions. One noise cell is one unit:
// divide the position by the feature size.
namespace Litho
{
struct Octaves
{
    int count = 4;
    float lacunarity = 2.f;
    float gain = 0.5f;
};

// Gradient noise, C2, zero on average, within [-1, 1].
float noise2(const Vec2& position, std::uint32_t seed = 0);
float noise3(const Vec3& position, std::uint32_t seed = 0);

// Octaves of noise, normalised to stay within [-1, 1].
float fbm2(const Vec2& position, std::uint32_t seed = 0, const Octaves& octaves = {});
float fbm3(const Vec3& position, std::uint32_t seed = 0, const Octaves& octaves = {});

// Sharp crests at 1, broad valleys toward 0; within [0, 1].
float ridged2(const Vec2& position,
              std::uint32_t seed = 0,
              const Octaves& octaves = {});
float ridged3(const Vec3& position,
              std::uint32_t seed = 0,
              const Octaves& octaves = {});

// Distance to the nearest of one jittered point per cell (F1).
float cellular2(const Vec2& position, std::uint32_t seed = 0);
float cellular3(const Vec3& position, std::uint32_t seed = 0);
} // namespace Litho
