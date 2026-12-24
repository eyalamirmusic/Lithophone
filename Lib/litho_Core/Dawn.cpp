#include "Dawn.h"

namespace Litho
{
namespace
{
Vec3 toward(float elevationDegrees, float azimuthDegrees)
{
    auto elevation = radians(elevationDegrees);
    return fromAzimuth(
        radians(azimuthDegrees), std::cos(elevation), std::sin(elevation));
}
} // namespace

float Dawn::afterRounds(int completedRounds)
{
    if (completedRounds <= 0)
        return night;

    if (completedRounds == 1)
        return glow;

    return completedRounds == 2 ? firstRays : sunrise;
}

float sunElevationDegrees(float dawn)
{
    using namespace Dawn;
    auto t = saturate(dawn);

    if (t < glow)
        return hermite(t, night, -9.f, 15.f, glow, -4.f, 15.9f);

    if (t < firstRays)
        return hermite(t, glow, -4.f, 15.9f, firstRays, 1.5f, 19.f);

    return hermite(t, firstRays, 1.5f, 19.f, sunrise, 9.f, 23.f);
}

float sunAzimuthDegrees(float dawn)
{
    return 8.f * saturate(dawn);
}

float moonElevationDegrees(float dawn)
{
    return lerp(28.f, 12.f, saturate(dawn));
}

Vec3 towardSun(float dawn)
{
    return toward(sunElevationDegrees(dawn), sunAzimuthDegrees(dawn));
}

Vec3 towardMoon(float dawn)
{
    return toward(moonElevationDegrees(dawn), 180.f);
}

float starVisibility(float dawn)
{
    return 1.f - smoothstep(0.08f, 0.72f, dawn);
}

float fireflyAmount(float dawn)
{
    return 1.f - smoothstep(0.35f, 0.85f, dawn);
}

float birdsong(float dawn)
{
    return smoothstep(0.4f, 1.f, dawn);
}

float mistAmount(float dawn)
{
    return lerp(1.f, 0.55f, smoothstep(0.2f, 1.f, dawn));
}
} // namespace Litho
