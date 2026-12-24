#pragma once

#include "Maths.h"

#include <array>
#include <string_view>

// Metres, seconds, kilograms, radians unless a name says degrees. +Y is up, east
// is +X, the origin is the pool's centre and still water lies at y = 0.
namespace Litho
{
namespace Layout
{
inline constexpr float waterLevel = 0.f;
inline constexpr float poolRadius = 6.5f;
inline constexpr float poolDepth = 0.45f;
inline constexpr float poolDeepestRadius = 3.5f;

inline constexpr float isletRadius = 1.8f;
inline constexpr float isletTop = 0.30f;

inline constexpr float shoreRadius = 8.5f;
inline constexpr float shoreTop = 0.25f;

inline constexpr float meadowRadius = 24.f;
inline constexpr float meadowTop = 1.8f;

// The cliffs rise from meadowRadius to rimRadius.
inline constexpr float rimRadius = 36.f;
inline constexpr float rimLowest = 8.f;
inline constexpr float rimHighest = 13.f;

// How far terrain meshes extend.
inline constexpr float terrainRadius = 42.f;

inline constexpr float gapAzimuth = 0.f;
inline constexpr float gapHalfWidth = radians(14.f);
inline constexpr float gapFadeEnd = radians(22.f);
inline constexpr float gapSaddleHeight = 2.5f;
inline constexpr float gapSaddleRadius = 31.f;

inline constexpr float playableRadius = 23.5f;

// Level ground under each stone, blending out to the meadow.
inline constexpr float padRadius = 2.2f;
inline constexpr float padBlendRadius = 3.2f;

inline constexpr float chimeTreeAzimuth = radians(144.f);
inline constexpr float chimeTreeRadius = 19.5f;
inline constexpr float chimeTreeHeight = 4.5f;
inline constexpr float chimeTreePadRadius = 1.5f;
inline constexpr float chimeTreePadBlendRadius = 2.5f;
inline constexpr int chimeCount = 5;

inline constexpr float playerStartX = 0.f;
inline constexpr float playerStartZ = 18.f;

// A yaw of 0 faces +Z, so Pip starts out facing -Z, toward the Heart.
inline constexpr float playerStartYaw = pi;

inline constexpr int looseRocksPerStone = 8;
inline constexpr int looseRocksOnShore = 15;
inline constexpr float looseRockSmallest = 0.12f;
inline constexpr float looseRockLargest = 0.40f;

inline constexpr int stoneCount = 5;
inline constexpr float stoneRingRadius = 13.f;

inline constexpr float stoneAzimuth(int index)
{
    return radians(36.f + 72.f * (float) index);
}

// The Heart's index wherever stones and Heart share one numbering.
inline constexpr int heartIndex = stoneCount;
inline constexpr float heartHeight = 5.2f;
inline constexpr float heartBaseWidth = 1.1f;

Vec3 chimeTreePosition();
Vec3 playerStart();
} // namespace Layout

struct StoneInfo
{
    int index = 0;
    float azimuth = 0.f;

    // On the ground at the stone's centre.
    Vec3 position;

    std::string_view note;
    float frequency = 0.f;
    float height = 0.f;

    // Linear RGB.
    Vec3 glyphColour;
};

const std::array<StoneInfo, Layout::stoneCount>& stones();
const StoneInfo& heart();

// stones()[index], or the Heart for Layout::heartIndex.
const StoneInfo& stoneOrHeart(int index);

namespace Pip
{
inline constexpr float height = 0.95f;
inline constexpr float capsuleRadius = 0.22f;

inline constexpr float runSpeed = 4.8f;
inline constexpr float walkSpeed = 2.2f;
inline constexpr float jumpApex = 0.9f;

// From the stone's centre.
inline constexpr float strikeReach = 1.9f;
inline constexpr float strikeCooldown = 0.45f;
} // namespace Pip
} // namespace Litho
