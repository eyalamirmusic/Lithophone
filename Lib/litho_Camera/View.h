#pragma once

#include <litho_Core/Maths.h>

namespace Litho::Camera
{
struct Pose
{
    Vec3 eye;
    Vec3 lookAt;
    float verticalFovDegrees = 50.f;
};

struct Target
{
    // The ground point under Pip.
    Vec3 position;
    Vec3 velocity;

    // 0 faces +Z, pi / 2 faces +X.
    float facingYaw = 0.f;
    bool grounded = true;
};

// Radians this frame. Positive yaw turns left, positive pitch looks up.
struct LookInput
{
    float yawDelta = 0.f;
    float pitchDelta = 0.f;
};

inline Vec3 headingVector(float yaw)
{
    return {std::sin(yaw), 0.f, std::cos(yaw)};
}

inline Vec3 lookVector(float yaw, float pitch)
{
    return headingVector(yaw) * std::cos(pitch) + Vec3 {0.f, std::sin(pitch), 0.f};
}

inline Vec3 rightVector(float yaw)
{
    return {-std::cos(yaw), 0.f, std::sin(yaw)};
}

inline float headingOf(const Vec3& direction)
{
    return std::atan2(direction.x, direction.z);
}

inline float elevationOf(const Vec3& direction)
{
    return std::atan2(direction.y, std::hypot(direction.x, direction.z));
}

// Angles, unlike a look-at point, blend without the view tumbling.
struct View
{
    Pose toPose() const
    {
        return {eye, eye + lookVector(yaw, pitch) * distance, fovDegrees};
    }

    Vec3 eye;
    float yaw = 0.f;
    float pitch = 0.f;
    float distance = 10.f;
    float fovDegrees = 50.f;
};
} // namespace Litho::Camera
