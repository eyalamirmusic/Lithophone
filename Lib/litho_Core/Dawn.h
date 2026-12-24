#pragma once

#include "Maths.h"

// Smooth curves of dawn, 0 (night) to 1 (sunrise). Input is clamped.
namespace Litho
{
namespace Dawn
{
// Where dawn rests at the start and after each completed round.
inline constexpr float night = 0.f;
inline constexpr float glow = 0.33f;
inline constexpr float firstRays = 0.66f;
inline constexpr float sunrise = 1.f;

// dawn once this many rounds (0 to 3) are done.
float afterRounds(int completedRounds);
} // namespace Dawn

float sunElevationDegrees(float dawn);
float sunAzimuthDegrees(float dawn);

float moonElevationDegrees(float dawn);

// Unit vectors from the world toward the light.
Vec3 towardSun(float dawn);
Vec3 towardMoon(float dawn);

// Amounts in 0..1.
float starVisibility(float dawn);
float fireflyAmount(float dawn);
float birdsong(float dawn);
float mistAmount(float dawn);
} // namespace Litho
