#include "Noise.h"
#include "Random.h"

#include <algorithm>
#include <array>

namespace Litho
{
namespace
{
constexpr float quintic(float t)
{
    return t * t * t * (t * (t * 6.f - 15.f) + 10.f);
}

std::array<Vec2, 64> makeDirections()
{
    auto directions = std::array<Vec2, 64> {};

    for (auto i = 0; i < 64; ++i)
    {
        auto angle = twoPi * (float) i / 64.f;
        directions[(std::size_t) i] = {std::cos(angle), std::sin(angle)};
    }

    return directions;
}

const std::array<Vec2, 64>& directionTable()
{
    static const auto table = makeDirections();
    return table;
}

// The twelve directions to a cube's edges, four of them twice.
float edgeDot(std::uint32_t bits, float x, float y, float z)
{
    auto h = bits & 15;
    auto u = h < 8 ? x : y;
    auto v = h < 4 ? y : h == 12 || h == 14 ? x : z;
    return ((h & 1) != 0 ? -u : u) + ((h & 2) != 0 ? -v : v);
}

// A shift per octave, so the lattices never line up.
constexpr auto octaveShift = 17.37f;

template <typename Position, typename Layer>
float layered(Position position,
              std::uint32_t seed,
              const Octaves& octaves,
              const Layer& layer)
{
    auto sum = 0.f;
    auto total = 0.f;
    auto weight = 1.f;

    for (auto i = 0; i < octaves.count; ++i)
    {
        sum += weight * layer(position, seed + (std::uint32_t) i * 1013U);
        total += weight;
        weight *= octaves.gain;
        position = position * octaves.lacunarity;

        for (auto axis = 0; axis < Position::size; ++axis)
            position[axis] += octaveShift;
    }

    return total > 0.f ? sum / total : 0.f;
}

float crest(float value)
{
    auto ridge = 1.f - std::abs(value);
    return ridge * ridge;
}
} // namespace

float noise2(const Vec2& position, std::uint32_t seed)
{
    auto cellX = std::floor(position.x);
    auto cellY = std::floor(position.y);
    auto x = position.x - cellX;
    auto y = position.y - cellY;
    auto ix = (int) cellX;
    auto iy = (int) cellY;

    const auto& directions = directionTable();

    auto corner = [&](int dx, int dy)
    {
        const auto& direction = directions[hash(ix + dx, iy + dy, seed) & 63];
        return direction.x * (x - (float) dx) + direction.y * (y - (float) dy);
    };

    auto u = quintic(x);
    auto low = lerp(corner(0, 0), corner(1, 0), u);
    auto high = lerp(corner(0, 1), corner(1, 1), u);

    return lerp(low, high, quintic(y)) * 1.41421f;
}

float noise3(const Vec3& position, std::uint32_t seed)
{
    auto cellX = std::floor(position.x);
    auto cellY = std::floor(position.y);
    auto cellZ = std::floor(position.z);
    auto x = position.x - cellX;
    auto y = position.y - cellY;
    auto z = position.z - cellZ;
    auto ix = (int) cellX;
    auto iy = (int) cellY;
    auto iz = (int) cellZ;

    auto corner = [&](int dx, int dy, int dz)
    {
        return edgeDot(hash(ix + dx, iy + dy, iz + dz, seed),
                       x - (float) dx,
                       y - (float) dy,
                       z - (float) dz);
    };

    auto u = quintic(x);
    auto v = quintic(y);

    auto face = [&](int dz)
    {
        return lerp(lerp(corner(0, 0, dz), corner(1, 0, dz), u),
                    lerp(corner(0, 1, dz), corner(1, 1, dz), u),
                    v);
    };

    return std::clamp(lerp(face(0), face(1), quintic(z)), -1.f, 1.f);
}

float fbm2(const Vec2& position, std::uint32_t seed, const Octaves& octaves)
{
    return layered(position, seed, octaves, noise2);
}

float fbm3(const Vec3& position, std::uint32_t seed, const Octaves& octaves)
{
    return layered(position, seed, octaves, noise3);
}

float ridged2(const Vec2& position, std::uint32_t seed, const Octaves& octaves)
{
    return layered(position,
                   seed,
                   octaves,
                   [](const Vec2& p, std::uint32_t s) { return crest(noise2(p, s)); });
}

float ridged3(const Vec3& position, std::uint32_t seed, const Octaves& octaves)
{
    return layered(position,
                   seed,
                   octaves,
                   [](const Vec3& p, std::uint32_t s) { return crest(noise3(p, s)); });
}

float cellular2(const Vec2& position, std::uint32_t seed)
{
    auto ix = (int) std::floor(position.x);
    auto iy = (int) std::floor(position.y);
    auto nearest = 8.f;

    for (auto y = iy - 1; y <= iy + 1; ++y)
        for (auto x = ix - 1; x <= ix + 1; ++x)
        {
            auto bits = hash(x, y, seed);
            auto point =
                Vec2 {(float) x + toUnit(bits), (float) y + toUnit(hash(bits))};
            nearest = std::min(nearest, lengthSquared(point - position));
        }

    return std::sqrt(nearest);
}

float cellular3(const Vec3& position, std::uint32_t seed)
{
    auto ix = (int) std::floor(position.x);
    auto iy = (int) std::floor(position.y);
    auto iz = (int) std::floor(position.z);
    auto nearest = 12.f;

    for (auto z = iz - 1; z <= iz + 1; ++z)
        for (auto y = iy - 1; y <= iy + 1; ++y)
            for (auto x = ix - 1; x <= ix + 1; ++x)
            {
                auto bits = hash(x, y, z, seed);
                auto second = hash(bits);
                auto point = Vec3 {(float) x + toUnit(bits),
                                   (float) y + toUnit(second),
                                   (float) z + toUnit(hash(second))};
                nearest = std::min(nearest, lengthSquared(point - position));
            }

    return std::sqrt(nearest);
}
} // namespace Litho
