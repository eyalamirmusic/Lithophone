#include <litho_Core/Layout.h>
#include <litho_Core/Terrain.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cstdio>

using namespace nano;
using namespace Litho;

namespace
{
template <typename Action>
void around(float radius, int steps, const Action& action)
{
    for (auto i = 0; i < steps; ++i)
    {
        auto azimuth = twoPi * (float) i / (float) steps;
        action(fromAzimuth(azimuth, radius), angleDifference(0.f, azimuth));
    }
}

float heightOut(float azimuthDegrees, float radius)
{
    auto place = fromAzimuth(radians(azimuthDegrees), radius);
    return groundHeight(place.x, place.z);
}

Surface surfaceOut(float azimuthDegrees, float radius)
{
    auto place = fromAzimuth(radians(azimuthDegrees), radius);
    return surfaceAt(place.x, place.z);
}
} // namespace

auto tContinuous = test("Terrain/isSmoothWherePipWalks") = []
{
    constexpr auto step = 0.02f;
    auto steepest = 0.f;
    auto sharpest = 0.f;

    for (auto z = -24.f; z <= 24.f; z += 0.11f)
        for (auto x = -24.f; x <= 24.f; x += 0.11f)
        {
            if (x * x + z * z > 23.9f * 23.9f)
                continue;

            auto here = groundHeight(x, z);
            auto before = (here - groundHeight(x - step, z)) / step;
            auto after = (groundHeight(x + step, z) - here) / step;

            steepest = std::max(steepest, std::abs(after));
            sharpest = std::max(sharpest, std::abs(after - before));
        }

    std::printf("meadow: steepest %.3f, sharpest change %.3f\n", steepest, sharpest);
    check(steepest < 0.7f);
    check(sharpest < 0.12f);
};

auto tPadsLevel = test("Terrain/padsAreLevel") = []
{
    for (const auto& stone: stones())
        around(1.f,
               32,
               [&](const Vec3& unit, float)
               {
                   for (auto r: {0.5f, 1.2f, 2.f, 2.19f})
                   {
                       auto p = stone.position + unit * r;
                       check(std::abs(groundHeight(p.x, p.z) - stone.position.y)
                             < 0.01f);
                   }
               });

    auto tree = Layout::chimeTreePosition();
    check(std::abs(groundHeight(tree.x + 1.4f, tree.z) - tree.y) < 0.01f);
};

auto tPool = test("Terrain/poolAndIslet") = []
{
    check(nearlyEqual(groundHeight(0.f, 0.f), Layout::isletTop, 0.03f));
    check(waterDepth(0.f, 0.f) < 0.f);

    around(3.5f,
           90,
           [](const Vec3& p, float)
           { check(nearlyEqual(waterDepth(p.x, p.z), Layout::poolDepth, 0.03f)); });

    around(5.8f, 90, [](const Vec3& p, float) { check(waterDepth(p.x, p.z) > 0.f); });
    around(7.3f, 90, [](const Vec3& p, float) { check(waterDepth(p.x, p.z) < 0.f); });
};

auto tDry = test("Terrain/noWaterBeyondTheShore") = []
{
    for (auto r = 7.3f; r < Layout::terrainRadius; r += 0.5f)
        around(r, 180, [](const Vec3& p, float) { check(waterDepth(p.x, p.z) < 0.f); });
};

auto tMeadow = test("Terrain/meadowStaysGentle") = []
{
    auto low = 100.f;
    auto high = -100.f;

    around(23.f,
           360,
           [&](const Vec3& p, float)
           {
               low = std::min(low, groundHeight(p.x, p.z));
               high = std::max(high, groundHeight(p.x, p.z));
               check(slopeDegrees(p.x, p.z) < 25.f);
           });

    check(low > 1.2f);
    check(high < 2.3f);
};

auto tSurfaces = test("Terrain/knownSurfaces") = []
{
    check(surfaceOut(20.f, 4.f) == Surface::Water);
    check(surfaceAt(0.9f, 0.f) == Surface::Pebbles);
    check(surfaceOut(90.f, 7.6f) == Surface::Pebbles);
    check(surfaceOut(72.f, 17.f) == Surface::Grass);
    check(surfaceOut(0.f, 27.f) == Surface::Grass);
    check(surfaceOut(200.f, 31.f) == Surface::Stone);

    for (const auto& stone: stones())
        check(surfaceAt(stone.position.x, stone.position.z) == Surface::Stone);
};

auto tMasks = test("Terrain/masks") = []
{
    for (const auto& stone: stones())
    {
        check(flagstoneMask(stone.position.x, stone.position.z) == 1.f);
        check(grassDensity(stone.position.x, stone.position.z) == 0.f);
    }

    check(grassDensity(0.f, 0.f) == 0.f);
    check(grassDensity(0.f, 5.f) == 0.f);
    check(flagstoneMask(0.f, 0.f) == 0.f);
    check(pathMask(20.f, 0.f) == 0.f);

    auto ringTotal = 0.f;
    auto meadowTotal = 0.f;
    around(13.f,
           360,
           [&](const Vec3& p, float) { ringTotal += pathMask(p.x, p.z); });
    around(20.f,
           360,
           [&](const Vec3& p, float) { meadowTotal += grassDensity(p.x, p.z); });
    check(ringTotal > 90.f);
    check(meadowTotal > 180.f);

    for (auto r = 0.f; r < Layout::terrainRadius; r += 0.7f)
        around(r,
               60,
               [](const Vec3& p, float)
               {
                   for (auto mask: {flagstoneMask(p.x, p.z),
                                    pathMask(p.x, p.z),
                                    grassDensity(p.x, p.z)})
                       check(mask >= 0.f && mask <= 1.f);
               });
};

auto tRim = test("Terrain/rimIsHighAndSteep") = []
{
    auto low = 100.f;
    auto high = 0.f;
    auto steepest = 0.f;
    auto steep = 0;
    auto count = 0;

    for (auto r = 24.f; r <= 36.f; r += 0.25f)
        around(r,
               720,
               [&](const Vec3& p, float azimuth)
               {
                   auto slope = slopeDegrees(p.x, p.z);
                   steepest = std::max(steepest, slope);
                   ++count;
                   steep += slope > 70.f ? 1 : 0;

                   if (r == 36.f && std::abs(azimuth) > radians(26.f))
                   {
                       low = std::min(low, groundHeight(p.x, p.z));
                       high = std::max(high, groundHeight(p.x, p.z));
                   }
               });

    auto steepShare = (float) steep / (float) count;
    std::printf("rim: y %.2f to %.2f, steepest %.1f deg, %.2f%% over 70 deg\n",
                low,
                high,
                steepest,
                100.f * steepShare);
    check(low > 7.8f);
    check(high < 13.5f);
    check(high - low > 2.f);
    check(steepest > 55.f && steepest < 78.f);
    // Only the risers between ledges.
    check(steepShare < 0.03f);
};

auto tGap = test("Terrain/gapIsALowSaddle") = []
{
    for (auto azimuth = -13.f; azimuth <= 13.f; azimuth += 1.f)
    {
        auto highest = 0.f;

        for (auto r = 24.f; r <= 42.f; r += 0.1f)
            highest = std::max(highest, heightOut(azimuth, r));

        check(highest > 2.2f && highest < 2.8f);
    }

    check(heightOut(30.f, 34.f) > heightOut(0.f, 34.f) + 4.f);
    check(heightOut(-30.f, 34.f) > heightOut(0.f, 34.f) + 4.f);
};

auto tDeterministic = test("Terrain/isDeterministic") = []
{
    auto first = groundHeight(9.3f, -17.1f);
    groundHeight(-30.f, 12.f);
    check(groundHeight(9.3f, -17.1f) == first);
    check(nearlyEqual(length(groundNormal(9.3f, -17.1f)), 1.f, 1.e-4f));
};
