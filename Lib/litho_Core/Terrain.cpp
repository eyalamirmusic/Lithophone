#include "Terrain.h"
#include "Layout.h"
#include "Noise.h"

#include <algorithm>
#include <array>
#include <cstddef>

namespace Litho
{
namespace
{
using namespace Layout;

enum Seed : std::uint32_t
{
    shorelineSeed = 101,
    undulationSeed = 211,
    bumpSeed = 307,
    rimHeightSeed = 401,
    cliffFootSeed = 503,
    cragSeed = 601,
    strataSeed = 701,
    plateauSeed = 809,
    pathSeed = 907,
    grassSeed = 1009,
    pebbleSeed = 1103
};

struct Place
{
    Place(float xToUse, float zToUse)
        : x(xToUse)
        , z(zToUse)
        , radius(std::sqrt(x * x + z * z))
    {
    }

    // Position over a feature size, for noise.
    Vec2 over(float size) const { return {x / size, z / size}; }

    // The same along a whole ray from the centre.
    Vec2 around(float scale) const
    {
        auto inverse = scale / std::max(radius, 0.001f);
        return {x * inverse, z * inverse};
    }

    float x;
    float z;
    float radius;
};

// The radius with the shoreline's wobble taken out: profiles run along this.
float shoreRadiusAt(const Place& place)
{
    auto r = place.radius;

    if (r <= poolDeepestRadius || r >= 13.f)
        return r;

    auto wobble = noise2(place.around(1.7f), shorelineSeed) * 0.45f
                  + noise2(place.around(4.1f), shorelineSeed + 1) * 0.12f;
    auto weight = smoothstep(poolDeepestRadius, 6.f, r)
                  * (1.f - smoothstep(shoreRadius, 13.f, r));

    return r - std::clamp(wobble, -0.4f, 0.4f) * weight;
}

float poolToMeadow(float r)
{
    if (r < isletRadius)
        return hermite(r, 0.f, isletTop, 0.f, isletRadius, 0.f, -0.3f);

    if (r < poolDeepestRadius)
        return hermite(
            r, isletRadius, 0.f, -0.3f, poolDeepestRadius, -poolDepth, 0.f);

    if (r < poolRadius)
        return hermite(
            r, poolDeepestRadius, -poolDepth, 0.f, poolRadius, 0.f, 0.15f);

    if (r < shoreRadius)
        return hermite(r, poolRadius, 0.f, 0.15f, shoreRadius, shoreTop, 0.11f);

    return hermite(r, shoreRadius, shoreTop, 0.11f, meadowRadius, meadowTop, 0.1f);
}

// Up to the saddle, then falling away so its far edge hides behind it.
float gapFloor(float r)
{
    if (r < gapSaddleRadius)
        return hermite(
            r, meadowRadius, meadowTop, 0.1f, gapSaddleRadius, gapSaddleHeight, 0.f);

    auto beyond = r - gapSaddleRadius;
    return gapSaddleHeight - 1.7f * smoothstep(0.f, 11.f, beyond);
}

float meadowRelief(const Place& place)
{
    auto r = place.radius;
    auto rolling = smoothstep(shoreRadius - 0.5f, 13.f, r)
                   * lerp(1.f, 0.4f, smoothstep(22.f, 28.f, r));
    auto rough = lerp(0.25f, 1.f, smoothstep(6.5f, 10.f, r));

    auto height = noise2(place.over(1.1f), bumpSeed) * 0.04f * rough;

    if (rolling > 0.f)
        height += rolling
                  * (noise2(place.over(8.f), undulationSeed) * 0.34f
                     + noise2(place.over(4.3f), undulationSeed + 1) * 0.07f);

    return height;
}

// 0 to 1 with rounded ends and a straight middle.
float ramp(float t)
{
    constexpr auto rounding = 0.2f;
    constexpr auto peak = 1.f / (1.f - rounding);

    if (t <= 0.f)
        return 0.f;

    if (t >= 1.f)
        return 1.f;

    if (t < rounding)
        return 0.5f * peak * t * t / rounding;

    if (t > 1.f - rounding)
        return 1.f - 0.5f * peak * (1.f - t) * (1.f - t) / rounding;

    return peak * (t - 0.5f * rounding);
}

float azimuthFromGap(const Place& place)
{
    return std::abs(std::remainder(std::atan2(place.z, place.x) - gapAzimuth, twoPi));
}

float gapAmount(const Place& place)
{
    auto azimuth = azimuthFromGap(place);

    if (azimuth >= gapFadeEnd)
        return 0.f;

    // Buttresses on the gap's walls; still nothing within gapHalfWidth.
    auto jag = radians(1.6f) * noise2(place.over(2.6f), cliffFootSeed + 1)
               * smoothstep(gapHalfWidth, radians(17.f), azimuth)
               * (1.f - smoothstep(radians(19.f), gapFadeEnd, azimuth));

    return 1.f - smoothstep(gapHalfWidth, gapFadeEnd, azimuth + jag);
}

// How far up the cliff a place is, 0 at the foot and 1 at the top. Always 0
// inside the meadow, however the foot wanders.
float cliffAmount(const Place& place)
{
    if (place.radius <= meadowRadius)
        return 0.f;

    auto foot = 0.7f + 0.7f * noise2(place.over(5.5f), cliffFootSeed);
    auto gullies = ridged2(place.over(4.5f), cragSeed, {.count = 1});
    auto distanceIn = place.radius - meadowRadius - foot - 1.3f * (1.f - gullies);

    return ramp(distanceIn / 10.f);
}

float cliffTop(const Place& place)
{
    // Broad highs and lows with narrower towers and notches between them.
    auto wander = noise2(place.around(2.3f), rimHeightSeed) * 1.3f
                  + noise2(place.around(6.5f), rimHeightSeed + 1) * 0.7f;
    auto height = 10.9f + 1.9f * std::clamp(wander, -1.f, 1.f);

    // Lower shoulders at the gap, or its walls would be sheer.
    auto shoulder =
        1.f - smoothstep(gapFadeEnd, radians(48.f), azimuthFromGap(place));
    height = lerp(height, 9.f, shoulder);

    auto rolling = noise2(place.over(7.f), plateauSeed) * 0.35f;
    auto fallAway = 0.12f * std::max(place.radius - rimRadius, 0.f);
    return height + rolling - fallAway;
}

float withCliffs(const Place& place, float floor)
{
    auto gap = gapAmount(place);
    auto amount = gap < 1.f ? cliffAmount(place) : 0.f;

    if (amount <= 0.f)
        return floor;

    auto rise = amount * (1.f - gap) * (cliffTop(place) - floor);
    auto body = smoothstep(0.f, 1.8f, rise);

    // Tilted, uneven strata: the slope steepens and eases with height, less so
    // on the gap's walls, which are steep already.
    constexpr auto stratum = 2.7f;
    auto tilt = 0.5f * noise2(place.over(11.f), strataSeed);
    auto ledges = std::sin(twoPi * (rise / stratum + tilt)) * stratum / twoPi;
    auto terracing = lerp(0.78f, 0.3f, smoothstep(0.f, 0.1f, gap));
    auto crags = ridged2(place.over(2.6f), cragSeed + 9, {.count = 2, .gain = 0.3f});

    return floor + rise + body * (0.3f * (crags - 0.6f) - terracing * ledges);
}

float naturalHeight(const Place& place)
{
    auto r = place.radius;
    auto relief = meadowRelief(place);

    if (r < meadowRadius)
        return poolToMeadow(shoreRadiusAt(place)) + relief;

    return withCliffs(place, gapFloor(r) + relief);
}

struct Pad
{
    float x = 0.f;
    float z = 0.f;
    float radius = 0.f;
    float blendRadius = 0.f;
    float height = 0.f;
};

Pad makePad(float azimuth, float distanceOut, float radius, float blendRadius)
{
    auto centre = fromAzimuth(azimuth, distanceOut);
    return {.x = centre.x,
            .z = centre.z,
            .radius = radius,
            .blendRadius = blendRadius,
            .height = naturalHeight({centre.x, centre.z})};
}

using Pads = std::array<Pad, stoneCount + 1>;

Pads makePads()
{
    auto result = Pads {};

    for (auto i = 0; i < stoneCount; ++i)
        result[(std::size_t) i] =
            makePad(stoneAzimuth(i), stoneRingRadius, padRadius, padBlendRadius);

    result.back() = makePad(chimeTreeAzimuth,
                            chimeTreeRadius,
                            chimeTreePadRadius,
                            chimeTreePadBlendRadius);
    return result;
}

// The stones' pads in order, then the chime tree's.
const Pads& pads()
{
    static const auto result = makePads();
    return result;
}

float distanceTo(const Pad& pad, const Place& place)
{
    auto x = place.x - pad.x;
    auto z = place.z - pad.z;
    return std::sqrt(x * x + z * z);
}

float distanceToStone(const Place& place)
{
    auto nearest = terrainRadius;

    for (auto i = std::size_t {0}; i < stoneCount; ++i)
        nearest = std::min(nearest, distanceTo(pads()[i], place));

    return nearest;
}

float heightAt(const Place& place)
{
    for (const auto& pad: pads())
    {
        auto away = distanceTo(pad, place);

        if (away <= pad.radius)
            return pad.height;

        if (away < pad.blendRadius)
            return lerp(pad.height,
                        naturalHeight(place),
                        smoothstep(pad.radius, pad.blendRadius, away));
    }

    return naturalHeight(place);
}

float slopeAt(const Place& place)
{
    return slopeDegrees(place.x, place.z);
}

// 1 where the ground is cliff or plateau rather than meadow or valley.
float rimRock(const Place& place)
{
    if (place.radius <= meadowRadius)
        return 0.f;

    return smoothstep(0.005f, 0.04f, cliffAmount(place))
           * (1.f - smoothstep(0.35f, 0.75f, gapAmount(place)));
}

bool isRock(const Place& place)
{
    // Nothing inside the meadow is steep enough.
    return place.radius > meadowRadius
           && (rimRock(place) > 0.5f || slopeAt(place) > 40.f);
}

float shoreEdge(const Place& place)
{
    return shoreRadius + noise2(place.over(1.6f), pebbleSeed) * 0.45f
           + noise2(place.over(0.5f), pebbleSeed + 1) * 0.12f;
}

float worn(float distanceAway)
{
    return 1.f - smoothstep(0.25f, 1.05f, distanceAway);
}
} // namespace

float groundHeight(float x, float z)
{
    return heightAt({x, z});
}

Vec3 groundPoint(float x, float z)
{
    return {x, groundHeight(x, z), z};
}

Vec3 groundNormal(float x, float z)
{
    constexpr auto step = 0.04f;

    auto slopeX = groundHeight(x + step, z) - groundHeight(x - step, z);
    auto slopeZ = groundHeight(x, z + step) - groundHeight(x, z - step);
    return normalize(Vec3 {-slopeX, 2.f * step, -slopeZ});
}

float slopeDegrees(float x, float z)
{
    return degrees(std::acos(std::clamp(groundNormal(x, z).y, -1.f, 1.f)));
}

float waterDepth(float x, float z)
{
    return waterLevel - groundHeight(x, z);
}

Surface surfaceAt(float x, float z)
{
    auto place = Place {x, z};

    if (place.radius < 9.5f)
    {
        if (waterDepth(x, z) > 0.03f)
            return Surface::Water;

        if (shoreRadiusAt(place) < shoreEdge(place))
            return Surface::Pebbles;
    }

    if (flagstoneMask(x, z) > 0.5f || isRock(place))
        return Surface::Stone;

    return Surface::Grass;
}

float flagstoneMask(float x, float z)
{
    return 1.f - smoothstep(padRadius, padRadius + 0.2f, distanceToStone({x, z}));
}

float pathMask(float x, float z)
{
    auto place = Place {x, z};

    if (place.radius < 10.f || place.radius > 21.f)
        return 0.f;

    auto warp = Vec2 {noise2(place.over(3.2f), pathSeed),
                      noise2(place.over(3.2f), pathSeed + 1)}
                * 0.55f;
    auto fray = noise2(place.over(0.8f), pathSeed + 2) * 0.22f;

    auto ring = std::abs(place.radius + warp.x - stoneRingRadius) + fray;

    // A line from the ring to the player's start.
    auto along = std::clamp(z, stoneRingRadius, playerStartZ);
    auto trail = length(Vec2 {x - playerStartX + warp.y, z - along}) + fray;

    auto patchy =
        remapClamped(noise2(place.over(2.3f), pathSeed + 3), -0.6f, 0.4f, 0.55f, 1.f);

    return std::max(worn(ring), worn(trail)) * patchy * (1.f - flagstoneMask(x, z));
}

float grassDensity(float x, float z)
{
    auto place = Place {x, z};

    if (place.radius < shoreRadius - 1.f)
        return 0.f;

    auto edge = shoreEdge(place);
    auto inland = smoothstep(edge, edge + 1.6f, shoreRadiusAt(place));
    auto offPads = smoothstep(padRadius + 0.05f, padRadius + 0.7f, distanceToStone(place));

    if (inland * offPads <= 0.f)
        return 0.f;

    auto offTrunk = smoothstep(0.3f, 1.3f, distanceTo(pads().back(), place));
    auto patches = remapClamped(
        fbm2(place.over(3.4f), grassSeed, {.count = 3}), -0.35f, 0.25f, 0.35f, 1.f);
    auto density =
        inland * offPads * offTrunk * patches * (1.f - 0.85f * pathMask(x, z));

    if (place.radius > meadowRadius)
        density *=
            (1.f - rimRock(place)) * (1.f - smoothstep(28.f, 40.f, slopeAt(place)));

    return density;
}
} // namespace Litho
