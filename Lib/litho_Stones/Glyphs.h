#pragma once

#include <litho_Core/Maths.h>

#include <vector>

// The carved symbols. The origin is the middle of the strike boss; y is up.
namespace Litho::Stones
{
struct Glyph
{
    // Below 0 inside the channels, the distance to their edge outside.
    float distance(const Vec2& point) const;

    // Lines with round ends; a dot has both ends in one place.
    struct Stroke
    {
        Vec2 from;
        Vec2 to;
        float halfWidth = 0.02f;
    };

    // Counter-clockwise from `start`, angles from +x.
    struct Arc
    {
        Vec2 centre;
        float radius = 0.2f;
        float start = 0.f;
        float sweep = twoPi;
        float halfWidth = 0.02f;
    };

    std::vector<Stroke> strokes;
    std::vector<Arc> arcs;
    Vec2 minimum;
    Vec2 maximum;
};

// Five symbols of one alphabet, low note to high: a ring round the boss, a
// stem, index + 1 dots under the ring, and a figure of index + 1 waves.
Glyph makeGlyph(int index, float scale);
} // namespace Litho::Stones
