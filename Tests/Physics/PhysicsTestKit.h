#pragma once

#include <NanoTest/NanoTest.h>
#include <litho_Physics/World.h>
#include <cmath>
#include <cstdio>
#include <numbers>

namespace PhysicsTests
{
using namespace nano;
using namespace Litho::Physics;
using eacp::Maths::dot;
using eacp::Maths::length;

constexpr auto dt = 1.f / 120.f;
constexpr auto groundTag = 7u;
constexpr auto rockTag = 21u;
constexpr auto stoneTag = 33u;
constexpr auto pipTag = 99u;
constexpr auto rockDensity = 2600.f;

// Half-metre cells, with a row and a column of samples exactly on the axes.
template <typename Height>
HeightField makeField(Height&& height, int side = 129, float halfExtent = 32.f)
{
    auto field = HeightField {side, halfExtent, {}};
    auto spacing = 2.f * halfExtent / (float) (side - 1);

    for (auto row = 0; row < side; ++row)
        for (auto column = 0; column < side; ++column)
            field.heights.push_back(height(-halfExtent + spacing * (float) column,
                                           -halfExtent + spacing * (float) row));

    return field;
}

template <typename Height>
WorldSettings worldOn(Height&& height)
{
    auto settings = WorldSettings {};
    settings.ground = makeField(height);
    settings.groundTag = groundTag;
    return settings;
}

inline WorldSettings flatWorld()
{
    return worldOn([](float, float) { return 0.f; });
}

inline float slopeOf(float degrees)
{
    return std::tan(degrees * std::numbers::pi_v<float> / 180.f);
}

// Flat up to x = 0, then rising toward +X.
inline WorldSettings rampWorld(float degrees)
{
    auto slope = slopeOf(degrees);
    return worldOn([=](float x, float) { return std::max(x, 0.f) * slope; });
}

inline void run(World& world, float seconds)
{
    auto steps = (int) std::lround(seconds / dt);

    for (auto step = 0; step < steps; ++step)
        world.step(dt);
}

inline Shape rockHull(float radius, int seed = 0)
{
    auto points = std::vector<Vec3> {};

    for (auto i = 0; i < 24; ++i)
    {
        auto height = 1.f - 2.f * ((float) i + 0.5f) / 24.f;
        auto ring = std::sqrt(1.f - height * height);
        auto angle = (float) i * 2.399963f + (float) seed;
        auto bump = 0.85f + 0.15f * std::sin((float) (i * 7 + seed * 3));
        points.push_back(
            Vec3 {ring * std::cos(angle), height * 0.8f, ring * std::sin(angle)}
            * (radius * bump));
    }

    return Shape::convexHull(points);
}

inline CharacterSettings pip()
{
    auto settings = CharacterSettings {};
    settings.tag = pipTag;
    return settings;
}
} // namespace PhysicsTests
