#pragma once

#include "Maths.h"

#include <cstddef>
#include <cstdint>

namespace Litho
{
// Stateless hashes: the same input always gives the same output.
constexpr std::uint32_t hash(std::uint32_t value)
{
    value ^= value >> 16;
    value *= 0x7feb352dU;
    value ^= value >> 15;
    value *= 0x846ca68bU;
    value ^= value >> 16;
    return value;
}

constexpr std::uint32_t hash(int x, int y, std::uint32_t seed = 0)
{
    return hash((std::uint32_t) x + hash((std::uint32_t) y + hash(seed + 0x9e3779b9U)));
}

constexpr std::uint32_t hash(int x, int y, int z, std::uint32_t seed)
{
    return hash((std::uint32_t) x + hash(y, z, seed));
}

// Any hash to a float in [0, 1).
constexpr float toUnit(std::uint32_t bits)
{
    return (float) (bits >> 8) * (1.f / 16777216.f);
}

constexpr float hashUnit(int x, std::uint32_t seed = 0)
{
    return toUnit(hash((std::uint32_t) x + hash(seed + 0x9e3779b9U)));
}

constexpr float hashUnit(int x, int y, std::uint32_t seed)
{
    return toUnit(hash(x, y, seed));
}

constexpr float hashUnit(int x, int y, int z, std::uint32_t seed)
{
    return toUnit(hash(x, y, z, seed));
}

// PCG32. Different streams with one seed are independent.
class Random
{
public:
    explicit Random(std::uint64_t seed, std::uint64_t stream = 0);

    std::uint32_t next();

    // [0, 1)
    float unit() { return toUnit(next()); }

    // [low, high)
    float range(float low, float high) { return low + (high - low) * unit(); }

    // [-extent, extent)
    float spread(float extent) { return range(-extent, extent); }

    // [0, count); 0 when count is not positive.
    int index(int count);

    bool chance(float probability) { return unit() < probability; }

    float angle() { return range(0.f, twoPi); }

    // Uniform by area.
    Vec2 inDisc(float radius = 1.f);

    // A uniform unit direction.
    Vec3 onSphere();

    // From any non-empty container with size() and operator[].
    template <typename Container>
    decltype(auto) pick(Container& items)
    {
        return items[(decltype(items.size())) index((int) items.size())];
    }

private:
    std::uint64_t state = 0;
    std::uint64_t increment = 1;
};
} // namespace Litho
