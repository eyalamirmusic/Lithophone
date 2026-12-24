#include "Glyphs.h"

#include <algorithm>
#include <cmath>
#include <functional>

namespace Litho::Stones
{
namespace
{
constexpr auto line = 0.021f;
constexpr auto fine = 0.017f;
constexpr auto dotSize = 0.03f;

struct Pen
{
    void dot(const Vec2& place, float radius = dotSize)
    {
        glyph.strokes.push_back({place * scale, place * scale, radius});
    }

    void stroke(const Vec2& from, const Vec2& to, float halfWidth = line)
    {
        glyph.strokes.push_back({from * scale, to * scale, halfWidth});
    }

    void arc(const Vec2& centre,
             float radius,
             float middle,
             float sweep,
             float halfWidth = line)
    {
        glyph.arcs.push_back({centre * scale,
                              radius * scale,
                              radians(middle - 0.5f * sweep),
                              radians(sweep),
                              halfWidth});
    }

    void ring(const Vec2& centre, float radius, float halfWidth = line)
    {
        arc(centre, radius, 0.f, 360.f, halfWidth);
    }

    void curve(const std::function<Vec2(float)>& at, int steps, float halfWidth = line)
    {
        for (auto i = 0; i < steps; ++i)
            stroke(at((float) i / (float) steps),
                   at((float) (i + 1) / (float) steps),
                   halfWidth);
    }

    // Both halves of a standing wave round the stem.
    void loops(int count, float bottom, float top, float width)
    {
        for (auto side: {-1.f, 1.f})
            curve(
                [=](float t)
                {
                    auto swing = std::sin(t * pi * (float) count);
                    auto swell = std::pow(std::abs(swing), 0.85f);
                    return Vec2 {side * width * swell * (swing < 0.f ? -1.f : 1.f),
                                 lerp(bottom, top, t)};
                },
                22 * count);
    }

    Glyph glyph;
    float scale = 1.f;
};
} // namespace

float Glyph::distance(const Vec2& point) const
{
    auto nearest = 10.f;

    for (auto& stroke: strokes)
    {
        auto along = stroke.to - stroke.from;
        auto offset = point - stroke.from;
        auto size = dot(along, along);
        auto t = size > 0.f ? saturate(dot(offset, along) / size) : 0.f;
        nearest = std::min(nearest, length(offset - along * t) - stroke.halfWidth);
    }

    for (auto& arc: arcs)
    {
        auto offset = point - arc.centre;
        auto toLine = std::abs(length(offset) - arc.radius);

        if (toLine - arc.halfWidth >= nearest)
            continue;

        auto angle = std::atan2(offset.y, offset.x) - arc.start;
        angle -= twoPi * std::floor(angle / twoPi);

        if (angle > arc.sweep)
        {
            auto end = [&](float at)
            {
                auto tip = Vec2 {std::cos(at), std::sin(at)} * arc.radius;
                return length(offset - tip);
            };
            toLine = std::min(end(arc.start), end(arc.start + arc.sweep));
        }

        nearest = std::min(nearest, toLine - arc.halfWidth);
    }

    return nearest;
}

Glyph makeGlyph(int index, float scale)
{
    auto pen = Pen {.scale = scale};
    constexpr auto top = 0.84f;

    // The boss does not scale, so neither does the ring that frames it.
    pen.glyph.arcs.push_back({{0.f, 0.f}, 0.208f, 0.f, twoPi, line});
    auto rim = 0.208f / scale;

    for (auto i = 0; i <= index; ++i)
    {
        auto angle = radians(-90.f + 23.f * ((float) i - 0.5f * (float) index));
        pen.dot(Vec2 {std::cos(angle), std::sin(angle)} * (rim + 0.085f), 0.024f);
    }

    switch (index)
    {
        case 0:
        {
            // One slow swell, open sky above it.
            pen.stroke({0.f, rim}, {0.f, top - 0.12f});
            pen.loops(1, rim, top - 0.12f, 0.31f);
            pen.arc({0.f, top - 0.12f}, 0.15f, 90.f, 190.f);
            pen.dot({0.f, top + 0.02f - 0.05f}, 0.036f);
            break;
        }
        case 1:
        {
            // Sound opening upward from the boss.
            pen.stroke({0.f, rim}, {0.f, top - 0.1f});
            pen.arc({0.f, 0.f}, 0.36f, 90.f, 118.f);
            pen.arc({0.f, 0.f}, 0.50f, 90.f, 98.f);
            pen.arc({0.f, 0.f}, 0.64f, 90.f, 74.f);
            pen.dot({-0.26f, 0.72f}, 0.034f);
            pen.dot({0.26f, 0.72f}, 0.034f);
            pen.ring({0.f, top - 0.04f}, 0.062f);
            break;
        }
        case 2:
        {
            // A travelling wave of three swings, a dot in the crook of each.
            pen.curve(
                [=](float t)
                {
                    return Vec2 {0.24f * std::sin(t * 3.f * pi),
                                 lerp(rim, top - 0.1f, t)};
                },
                60);
            pen.stroke({0.f, rim}, {0.f, top - 0.04f}, fine);
            pen.dot({0.f, top + 0.03f}, 0.032f);

            for (auto i = 0; i < 3; ++i)
            {
                auto side = i % 2 == 0 ? -1.f : 1.f;
                auto y = lerp(rim, top - 0.1f, ((float) i + 0.5f) / 3.f);
                pen.dot({side * 0.15f, y}, 0.036f);
                pen.dot({side * 0.30f, y}, 0.024f);
            }
            break;
        }
        case 3:
        {
            // Rings on still water, held between two rails.
            auto centre = Vec2 {0.f, 0.545f};
            pen.stroke({0.f, rim}, {0.f, centre.y - 0.27f});
            pen.ring(centre, 0.27f);
            pen.ring(centre, 0.155f);
            pen.dot(centre, 0.05f);
            pen.arc(centre, 0.385f, 0.f, 92.f);
            pen.arc(centre, 0.385f, 180.f, 92.f);
            pen.dot({0.f, top + 0.045f}, 0.032f);
            break;
        }
        default:
        {
            // Five quick loops, narrowing as they climb.
            auto bottom = rim;

            for (auto i = 0; i < 5; ++i)
            {
                auto y = lerp(rim + 0.09f, top - 0.1f, (float) i / 4.f);
                auto wide = 0.34f - 0.055f * (float) i;
                pen.arc({0.f, y + wide * 1.25f}, wide * 1.25f, -90.f, 100.f);
            }

            pen.stroke({0.f, bottom}, {0.f, top - 0.04f});
            pen.dot({0.f, top + 0.035f}, 0.034f);
            break;
        }
    }

    auto& glyph = pen.glyph;
    glyph.minimum = {1.f, 1.f};
    glyph.maximum = {-1.f, -1.f};

    for (auto y = -0.6f; y < 1.5f; y += 0.01f)
    {
        for (auto x = -0.7f; x < 0.7f; x += 0.01f)
        {
            if (glyph.distance({x, y}) > 0.f)
                continue;

            glyph.minimum = {std::min(glyph.minimum.x, x),
                             std::min(glyph.minimum.y, y)};
            glyph.maximum = {std::max(glyph.maximum.x, x),
                             std::max(glyph.maximum.y, y)};
        }
    }

    return glyph;
}
} // namespace Litho::Stones
