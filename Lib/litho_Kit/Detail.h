#pragma once

#include "Types.h"

#include <algorithm>
#include <cmath>

// Shared by the toolkit's own sources; not part of its interface.
namespace Litho::Kit::Detail
{
using eacp::Maths::cross;
using eacp::Maths::dot;
using eacp::Maths::halfPi;
using eacp::Maths::length;
using eacp::Maths::normalize;
using eacp::Maths::pi;
using eacp::Maths::twoPi;

constexpr std::uint32_t scramble(std::uint32_t value)
{
    value ^= value >> 16;
    value *= 0x7feb352dU;
    value ^= value >> 15;
    value *= 0x846ca68bU;
    value ^= value >> 16;
    return value;
}

constexpr std::uint32_t cellHash(int x, int y, int z, std::uint32_t seed)
{
    return scramble(
        (std::uint32_t) x
        + scramble((std::uint32_t) y
                   + scramble((std::uint32_t) z + scramble(seed + 0x9e3779b9U))));
}

constexpr float unit(std::uint32_t bits)
{
    return (float) (bits >> 8) * (1.f / 16777216.f);
}

// A small deterministic stream of numbers.
struct Stream
{
    explicit Stream(std::uint32_t seed)
        : state(scramble(seed + 0x51ed270bU))
    {
    }

    std::uint32_t bits() { return scramble(state += 0x9e3779b9U); }
    float next() { return unit(bits()); }
    float range(float low, float high) { return low + (high - low) * next(); }

    std::uint32_t state;
};

constexpr float mixFloat(float from, float to, float amount)
{
    return from + (to - from) * amount;
}

constexpr float clamp01(float value)
{
    return value < 0.f ? 0.f : value > 1.f ? 1.f : value;
}

constexpr float smooth(float low, float high, float value)
{
    auto t = clamp01((value - low) / (high - low));
    return t * t * (3.f - 2.f * t);
}

constexpr int wrapped(int value, int period)
{
    auto remainder = value % period;
    return remainder < 0 ? remainder + period : remainder;
}

inline float smoothMinimum(float a, float b, float softness)
{
    if (softness <= 0.f)
        return std::min(a, b);

    auto h = std::max(softness - std::abs(a - b), 0.f) / softness;
    return std::min(a, b) - h * h * softness * 0.25f;
}

inline Vec3 anyPerpendicular(const Vec3& direction)
{
    auto axis = std::abs(direction.y) < 0.9f ? Vec3 {0, 1, 0} : Vec3 {1, 0, 0};
    return normalize(cross(axis, direction));
}

// Gradient noise in [-1, 1], one cell per unit.
float solidNoise(const Vec3& position, std::uint32_t seed);
float solidFbm(const Vec3& position, std::uint32_t seed, int octaves);

// Centripetal Catmull-Rom from p1 to p2.
template <typename V>
V catmullRom(const V& p0, const V& p1, const V& p2, const V& p3, float t)
{
    auto step = [](const V& a, const V& b)
    { return std::max(std::sqrt(length(b - a)), 1.e-4f); };

    auto t1 = step(p0, p1);
    auto t2 = t1 + step(p1, p2);
    auto t3 = t2 + step(p2, p3);
    auto s = mixFloat(t1, t2, t);

    auto between = [s](const V& a, const V& b, float ta, float tb)
    { return a * ((tb - s) / (tb - ta)) + b * ((s - ta) / (tb - ta)); };

    auto a1 = between(p0, p1, 0.f, t1);
    auto a2 = between(p1, p2, t1, t2);
    auto a3 = between(p2, p3, t2, t3);
    auto b1 = between(a1, a2, 0.f, t2);
    auto b2 = between(a2, a3, t1, t3);
    return between(b1, b2, t1, t2);
}

// Which vertices share a position: groups[vertex] is a number below count.
struct PositionGroups
{
    Vector<int> groups;
    int count = 0;
};

PositionGroups groupPositions(const Vector<Vertex>& vertices);

// Appends (columns + 1) x (rows + 1) vertices from vertexAt(column, row) and
// their triangles. Seen from the front, columns run right and rows run down.
template <typename VertexAt>
void appendGrid(Primitive& primitive, int columns, int rows, VertexAt&& vertexAt)
{
    auto first = (std::uint32_t) primitive.vertices.size();
    auto stride = (std::uint32_t) columns + 1;

    for (auto row = 0; row <= rows; ++row)
        for (auto column = 0; column <= columns; ++column)
            primitive.vertices.add(vertexAt(column, row));

    for (auto row = 0; row < rows; ++row)
    {
        for (auto column = 0; column < columns; ++column)
        {
            auto topLeft =
                first + (std::uint32_t) row * stride + (std::uint32_t) column;
            auto topRight = topLeft + 1;
            auto bottomLeft = topLeft + stride;
            auto bottomRight = bottomLeft + 1;

            primitive.indices.add({topLeft, bottomLeft, bottomRight});
            primitive.indices.add({topLeft, bottomRight, topRight});
        }
    }
}

// Drops collapsed triangles and unused vertices, then sets tangents and bounds.
void finish(Primitive& primitive);

// Whole repeats of a texture around a seam of this many metres; 1 for
// uvPerMetre 0.
inline float wholeRepeats(float metres, float uvPerMetre)
{
    return std::max(1.f, std::round(metres * uvPerMetre));
}
} // namespace Litho::Kit::Detail
