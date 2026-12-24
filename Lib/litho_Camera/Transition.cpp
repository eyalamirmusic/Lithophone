#include "Transition.h"

#include <algorithm>

namespace Litho::Camera
{
namespace
{
enum Channel : std::size_t
{
    eyeX,
    eyeY,
    eyeZ,
    viewYaw,
    viewPitch,
    viewDistance,
    viewFov
};

// From 1 to 0 with no velocity or acceleration at either end.
float easedOut(float t)
{
    t = saturate(t);
    return 1.f - t * t * t * (10.f - 15.f * t + 6.f * t * t);
}

// From 0 to 0, leaving with a slope of 1.
float runOut(float t)
{
    t = saturate(t);
    return t * (1.f - t * t * (6.f - 8.f * t + 3.f * t * t));
}
} // namespace

Transition::Channels Transition::split(const View& view)
{
    return {view.eye.x,
            view.eye.y,
            view.eye.z,
            view.yaw,
            view.pitch,
            view.distance,
            view.fovDegrees};
}

View Transition::join(const Channels& channels)
{
    return {.eye = {channels[eyeX], channels[eyeY], channels[eyeZ]},
            .yaw = channels[viewYaw],
            .pitch = channels[viewPitch],
            .distance = channels[viewDistance],
            .fovDegrees = channels[viewFov]};
}

Transition::Channels Transition::between(const View& from, const View& to)
{
    auto start = split(from);
    auto end = split(to);
    auto result = Channels {};

    for (auto i = std::size_t {0}; i < result.size(); ++i)
        result[i] = end[i] - start[i];

    result[viewYaw] = angleDifference(start[viewYaw], end[viewYaw]);
    return result;
}

void Transition::begin(const Motion& from,
                       const Motion& to,
                       float seconds,
                       const Vec3& centre,
                       bool aroundToUse,
                       float archToUse,
                       bool theLongWay)
{
    around = aroundToUse;
    arch = archToUse;
    duration = seconds;
    elapsed = 0.f;

    offset = between(to.before, from.now);

    // Turn the way the eye swings, so that the centre stays in view.
    if (around)
    {
        auto takeoff = from.now.eye - centre;
        landing = to.before.eye - centre;
        swing = angleDifference(azimuthOf(landing), azimuthOf(takeoff));
        reach = std::hypot(takeoff.x, takeoff.z) - std::hypot(landing.x, landing.z);

        if (theLongWay)
            swing -= std::copysign(twoPi, swing);

        auto withSwing = -swing + angleDifference(-swing, offset[viewYaw]);

        if (theLongWay || std::abs(withSwing) < 1.3f * pi)
            offset[viewYaw] = withSwing;
    }

    auto fromStep = between(from.before, from.now);
    auto toStep = between(to.before, to.now);

    for (auto i = std::size_t {0}; i < offset.size(); ++i)
        offsetVelocity[i] = fromStep[i] / from.step - toStep[i] / to.step;
}

Vec3 Transition::eyeOffset(float remaining) const
{
    auto rise = offset[eyeY] * remaining;

    if (arch > 0.f)
    {
        auto t = progress();
        auto hump = 4.f * t * (1.f - t);
        rise = offset[eyeY] * easedOut(t * std::sqrt(t)) + arch * hump * hump;
    }

    if (!around)
        return {offset[eyeX] * remaining, rise, offset[eyeZ] * remaining};

    auto place = fromAzimuth(
        azimuthOf(landing) + swing * remaining,
        std::hypot(landing.x, landing.z) + reach * remaining,
        landing.y + rise);
    return place - landing;
}

View Transition::apply(const View& live, float dt)
{
    if (!active())
        return live;

    elapsed += dt;

    // Shorter than the whole move, or a fast start would overshoot far.
    auto coast = std::min(duration, 1.2f);
    auto remaining = easedOut(elapsed / duration);
    auto carried = coast * runOut(elapsed / coast);
    auto channels = split(live);

    for (auto i = std::size_t {0}; i < channels.size(); ++i)
        channels[i] += offsetVelocity[i] * carried;

    for (auto i = std::size_t {viewYaw}; i < channels.size(); ++i)
        channels[i] += offset[i] * remaining;

    auto result = join(channels);
    result.eye += eyeOffset(remaining);
    return result;
}

float Transition::progress() const
{
    return saturate(elapsed / duration);
}
} // namespace Litho::Camera
