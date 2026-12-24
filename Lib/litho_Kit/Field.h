#pragma once

#include "Parallel.h"
#include "Types.h"

#include <algorithm>
#include <cmath>
#include <functional>

// Pictures of floats that tile: reading past an edge comes back in at the
// other. Row 0 is v = 0, the top. Positions and sizes are in tiles, 0 to 1, so
// nothing depends on the resolution.
namespace Litho::Kit
{
template <typename T>
struct FieldOf
{
    FieldOf() = default;

    explicit FieldOf(int sizeToUse, const T& value = {})
        : size(sizeToUse)
    {
        values.resize(size * size, value);
    }

    T& at(int x, int y) { return values[y * size + x]; }
    const T& at(int x, int y) const { return values[y * size + x]; }

    const T& wrapped(int x, int y) const { return at(wrap(x), wrap(y)); }

    int wrap(int place) const
    {
        auto remainder = place % size;
        return remainder < 0 ? remainder + size : remainder;
    }

    // Bilinear.
    T sample(float u, float v) const
    {
        auto x = u * (float) size - 0.5f;
        auto y = v * (float) size - 0.5f;
        auto left = std::floor(x);
        auto top = std::floor(y);
        auto dx = x - left;
        auto dy = y - top;
        auto column = (int) left;
        auto row = (int) top;

        return (wrapped(column, row) * (1.f - dx) + wrapped(column + 1, row) * dx)
                   * (1.f - dy)
               + (wrapped(column, row + 1) * (1.f - dx)
                  + wrapped(column + 1, row + 1) * dx)
                     * dy;
    }

    int size = 0;
    Vector<T> values;
};

using Field = FieldOf<float>;

// Linear light.
using ColourField = FieldOf<Vec3>;

// A field from any function of the texel's (u, v), run in parallel.
template <typename Function>
auto makeField(int size, Function&& function)
{
    using T = std::decay_t<decltype(function(0.f, 0.f))>;
    auto field = FieldOf<T>(size);

    parallelRanges(
        size,
        [&](int begin, int end)
        {
            for (auto y = begin; y < end; ++y)
                for (auto x = 0; x < size; ++x)
                    field.at(x, y) = function(((float) x + 0.5f) / (float) size,
                                              ((float) y + 0.5f) / (float) size);
        },
        8);

    return field;
}

// function(a, b, ...) at every texel of fields of one size, in parallel.
template <typename Function, typename First, typename... Rest>
auto combine(Function&& function,
             const FieldOf<First>& first,
             const FieldOf<Rest>&... rest)
{
    using T = std::decay_t<decltype(function(first.values[0], rest.values[0]...))>;
    auto field = FieldOf<T>(first.size);

    parallelRanges(
        first.size,
        [&](int begin, int end)
        {
            for (auto i = begin * first.size; i < end * first.size; ++i)
                field.values[i] = function(first.values[i], rest.values[i]...);
        },
        8);

    return field;
}

// Noise. `cells` is how many of the largest features fit across the tile;
// cellsDown, when set, stretches them. All results are within 0..1, noise
// averaging 0.5.
struct NoiseShape
{
    int cells = 8;
    int octaves = 5;
    float gain = 0.5f;
    std::uint32_t seed = 1;
    int cellsDown = 0;
};

// Soft clouds: octaves of gradient noise. octaves = 1 is plain noise.
Field fbm(int size, const NoiseShape& shape = {});

// Sharp crests at 1.
Field ridged(int size, const NoiseShape& shape = {});

struct Cells
{
    // Distance to the nearest and second nearest point, in cells.
    Field nearest;
    Field second;

    // A random number per cell.
    Field id;

    // second - nearest: 0 along the borders, for cracks and plates.
    Field borders() const;
};

// One point per cell, off centre by up to jitter / 2. Octaves are ignored.
Cells cellular(int size, const NoiseShape& shape = {}, float jitter = 1.f);

// Reads field from places pushed by the two others (0.5 is no push) by up to
// `amount` tiles.
Field warp(const Field& field, const Field& pushX, const Field& pushY, float amount);

// The same with noise made here.
Field warp(const Field& field, float amount, const NoiseShape& shape);

// Curves.
Field levels(const Field& field, float black, float white, float gamma = 1.f);

// A soft step: 0 at low, 1 at high.
Field step(const Field& field, float low, float high);
Field remap(const Field& field, float low, float high);
Field invert(const Field& field);

// Stretches the field to exactly 0..1.
Field normalised(const Field& field);

enum class Blend
{
    Normal,
    Add,
    Subtract,
    Multiply,
    Screen,
    Overlay,
    Lighten,
    Darken
};

Field blend(const Field& base, const Field& top, Blend mode, float amount = 1.f);
Field blend(const Field& base, const Field& top, Blend mode, const Field& mask);
ColourField blend(const ColourField& base,
                  const ColourField& top,
                  Blend mode,
                  const Field& mask);

// Gaussian-like; radius in tiles.
Field blur(const Field& field, float radius);

// Steepness of a height field: 0 flat, 1 at `steepest`, a rise per run with
// heights reading as `relief` tiles.
Field slope(const Field& height, float relief, float steepest = 1.f);

// 0.5 where even, above it on ridges and edges, below in hollows, over
// features about `radius` tiles wide.
Field curvature(const Field& height, float radius, float strength = 4.f);

// Openness: 1 in the open, lower in hollows, summed over several radii.
Field occlusion(const Field& height, float radius = 0.02f, float strength = 4.f);

struct Stamps
{
    int count = 200;

    // In tiles.
    float minimumRadius = 0.004f;
    float maximumRadius = 0.012f;

    // More small ones above 1.
    float sizeBias = 2.f;

    // Lumpy outlines and squashing, both 0..1.
    float irregularity = 0.3f;
    float stretch = 0.3f;

    // Each stamp's strength is between this and 1.
    float faintest = 0.4f;

    // Keeps stamps from overlapping where there is room.
    bool spread = false;
    std::uint32_t seed = 1;
};

// The value of a stamp at a distance from its centre, 0 to 1 at its rim.
using StampProfile = std::function<float(float)>;

StampProfile softDot(float hardness = 0.5f);
StampProfile dome();
StampProfile ringShape(float width = 0.25f);

// Blobs scattered over a field of 0, the strongest showing.
Field scatter(int size, const Stamps& stamps, const StampProfile& profile = dome());

struct Scratches
{
    int count = 80;
    float minimumLength = 0.05f;
    float maximumLength = 0.4f;

    // In tiles; deeper in the middle than at the ends.
    float width = 0.0012f;

    // Radians from u; spread either way.
    float angle = 0.f;
    float angleSpread = 3.14159f;
    float bend = 0.1f;
    float faintest = 0.2f;
    std::uint32_t seed = 1;
};

// 0 with scratches up to 1.
Field scratches(int size, const Scratches& settings = {});

// Colour. srgb(0x8a7f70) is the colour a picker shows.
Vec3 srgb(std::uint32_t hex);

struct ColourStop
{
    float at = 0.f;
    Vec3 colour;
};

ColourField ramp(const Field& field, const Vector<ColourStop>& stops);
ColourField mix(const ColourField& a, const ColourField& b, const Field& mask);
ColourField mix(const ColourField& a, const Vec3& b, const Field& mask);
ColourField multiply(const ColourField& colour, const Field& brightness);
} // namespace Litho::Kit
