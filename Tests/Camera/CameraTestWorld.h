#pragma once

#include <litho_Camera/Rig.h>
#include <litho_Core/Layout.h>
#include <litho_Core/Random.h>

#include <algorithm>
#include <cmath>

namespace CameraTest
{
using namespace Litho;
using namespace Litho::Camera;

// Bumps in the meadow and a steep wall around it.
inline float bumpyGround(float x, float z)
{
    auto bumps = 0.35f * std::sin(x * 0.9f) * std::cos(z * 0.7f)
                 + 0.2f * std::sin(x * 0.31f + z * 0.43f);
    auto wall = 9.f * smoothstep(24.f, 33.f, std::hypot(x, z));
    return bumps + wall;
}

inline Settings bumpySettings()
{
    auto result = Settings::forHollow();
    result.groundHeight = bumpyGround;

    for (auto& obstacle: result.obstacles)
        obstacle.base.y = bumpyGround(obstacle.base.x, obstacle.base.z);

    result.heart.y = bumpyGround(0.f, 0.f);
    return result;
}

inline Settings openField()
{
    return {};
}

inline float aboveGround(const Settings& settings, const Vec3& eye)
{
    return eye.y - settings.groundHeight(eye.x, eye.z);
}

inline bool isInside(const Obstacle& obstacle, const Vec3& eye)
{
    return std::hypot(eye.x - obstacle.base.x, eye.z - obstacle.base.z)
               < obstacle.radius
           && eye.y < obstacle.base.y + obstacle.height;
}

inline bool isClear(const Settings& settings, const Vec3& eye)
{
    if (aboveGround(settings, eye) < settings.groundClearance)
        return false;

    for (const auto& obstacle: settings.obstacles)
        if (isInside(obstacle, eye))
            return false;

    return true;
}

// Inside a 16:9 frame; 1 is its very edge.
inline float frameExtent(const Pose& pose, const Vec3& point)
{
    auto forward = normalize(pose.lookAt - pose.eye);
    auto right = normalize(cross(forward, {0.f, 1.f, 0.f}));
    auto up = cross(right, forward);
    auto offset = point - pose.eye;
    auto depth = dot(offset, forward);

    if (depth <= 0.f)
        return 100.f;

    auto half = std::tan(0.5f * radians(pose.verticalFovDegrees)) * depth;
    return std::max(std::abs(dot(offset, up)) / half,
                    std::abs(dot(offset, right)) / (half * 16.f / 9.f));
}

// Runs between random places, kept out of the obstacles, with stops and jumps.
class Walker
{
public:
    Walker(const Settings& settingsToUse, std::uint32_t seed)
        : settings(settingsToUse)
        , random(seed)
    {
        target.position = {0.f, settings.groundHeight(0.f, 18.f), 18.f};
        target.facingYaw = pi;
    }

    const Target& walk(float dt)
    {
        untilChoice -= dt;

        if (untilChoice <= 0.f)
            choose();

        auto toGoal = goal - target.position;
        toGoal.y = 0.f;
        auto wanted = length(toGoal) > 0.5f ? normalize(toGoal) * speed : Vec3 {};
        target.velocity = approach(target.velocity, wanted, 9.f, dt);

        auto place = target.position + target.velocity * dt;

        for (const auto& obstacle: settings.obstacles)
        {
            auto out = place - obstacle.base;
            out.y = 0.f;
            auto nearest = obstacle.radius + Pip::capsuleRadius;

            if (length(out) < nearest)
                place = obstacle.base + normalize(out) * nearest;
        }

        air = std::max(air - dt, 0.f);
        auto jump = 4.f * Pip::jumpApex * (air / 0.85f) * (1.f - air / 0.85f);
        place.y = settings.groundHeight(place.x, place.z) + jump;
        target.position = place;
        target.grounded = air == 0.f;

        if (length(target.velocity) > 0.3f)
            target.facingYaw = headingOf(target.velocity);

        return target;
    }

    LookInput look(float dt) const { return {lookYaw * dt, lookPitch * dt}; }

private:
    void choose()
    {
        untilChoice = random.range(0.3f, 3.f);
        // One by one, as arguments may be evaluated in any order.
        auto azimuth = random.range(0.f, twoPi);
        auto radius = random.range(1.f, 23.f);
        goal = fromAzimuth(azimuth, radius);
        speed = random.range(0.f, 1.f) < 0.2f ? 0.f : random.range(2.f, 4.8f);

        auto steers = random.range(0.f, 1.f) < 0.6f;
        lookYaw = steers ? random.range(-3.f, 3.f) : 0.f;
        lookPitch = steers ? random.range(-1.f, 1.f) : 0.f;

        if (random.range(0.f, 1.f) < 0.3f)
            air = 0.85f;
    }

    const Settings& settings;
    Random random;
    Target target;
    Vec3 goal;
    float speed = 0.f;
    float untilChoice = 0.f;
    float air = 0.f;
    float lookYaw = 0.f;
    float lookPitch = 0.f;
};

// The fastest and the most abrupt the camera has been.
struct Smoothness
{
    void add(const Pose& pose, float dt)
    {
        if (count > 0)
        {
            auto eyeNow = (pose.eye - last.eye) / dt;
            auto lookNow = (pose.lookAt - last.lookAt) / dt;
            eyeSpeed = std::max(eyeSpeed, length(eyeNow));
            lookSpeed = std::max(lookSpeed, length(lookNow));

            if (count > 1)
            {
                if (length(eyeNow - eyeVelocity) > eyeJolt)
                {
                    eyeJolt = length(eyeNow - eyeVelocity);
                    joltedAt = (float) count * dt;
                }

                lookJolt = std::max(lookJolt, length(lookNow - lookVelocity));
            }

            eyeVelocity = eyeNow;
            lookVelocity = lookNow;
        }

        last = pose;
        ++count;
    }

    // Metres per second, and its change from one frame to the next.
    float eyeSpeed = 0.f;
    float lookSpeed = 0.f;
    float eyeJolt = 0.f;
    float lookJolt = 0.f;

    // When the eye's worst was, in seconds.
    float joltedAt = 0.f;

    Pose last;
    Vec3 eyeVelocity;
    Vec3 lookVelocity;
    int count = 0;
};
} // namespace CameraTest
