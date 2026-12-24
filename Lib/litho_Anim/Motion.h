#pragma once

#include <litho_Core/Maths.h>

#include <algorithm>
#include <initializer_list>

namespace Litho::Anim
{
constexpr auto up = Vec3 {0.f, 1.f, 0.f};

inline Quat yawed(float radians)
{
    return Quat::fromAxisAngle({0.f, 1.f, 0.f}, radians);
}

// Positive tips forward: +Y toward +Z.
inline Quat pitched(float radians)
{
    return Quat::fromAxisAngle({1.f, 0.f, 0.f}, radians);
}

// Positive raises the left (+X) side.
inline Quat rolled(float radians)
{
    return Quat::fromAxisAngle({0.f, 0.f, 1.f}, radians);
}

inline Vec3 forwardOf(float yaw)
{
    return {std::sin(yaw), 0.f, std::cos(yaw)};
}

inline Vec3 leftOf(float yaw)
{
    return {std::cos(yaw), 0.f, -std::sin(yaw)};
}

inline Vec3 flat(const Vec3& vector)
{
    return {vector.x, 0.f, vector.z};
}

inline Vec3 normalizeOr(const Vec3& vector, const Vec3& fallback)
{
    auto size = length(vector);
    return size > 1.0e-5f ? vector * (1.f / size) : fallback;
}

inline Vec3 clampedLength(const Vec3& vector, float most)
{
    auto size = length(vector);
    return size > most ? vector * (most / size) : vector;
}

inline Vec3 scaled(const Vec3& a, const Vec3& b)
{
    return {a.x * b.x, a.y * b.y, a.z * b.z};
}

// The rotation whose axes are x, y and x cross y; x is made square to y.
Quat fromXY(const Vec3& x, const Vec3& y);

// The rotation whose axes are y and z; z is made square to y.
Quat fromYZ(const Vec3& y, const Vec3& z);

struct SpringShape
{
    float frequency = 4.f;
    float damping = 1.f;
};

// Implicit, so it cannot blow up whatever the step.
template <typename T>
struct Spring
{
    void reset(const T& valueToUse = {})
    {
        value = valueToUse;
        velocity = {};
    }

    const T& update(const T& target, const SpringShape& shape, float dt)
    {
        auto omega = twoPi * shape.frequency;
        auto stiffness = omega * omega;
        auto drag = 2.f * shape.damping * omega;

        velocity = (velocity + (target - value) * (stiffness * dt))
                   * (1.f / (1.f + drag * dt + stiffness * dt * dt));
        value = value + velocity * dt;
        return value;
    }

    T value {};
    T velocity {};
};

struct Key
{
    float time = 0.f;
    float value = 0.f;
};

// Eased between keys, resting at each of them; held outside.
float evaluate(std::initializer_list<Key> keys, float time);

struct Limb
{
    // The knee or elbow, and where the end really is once out of reach.
    Vec3 middle;
    Vec3 end;

    // For bones along -Y with +Z in front.
    Quat upper;
    Quat lower;
};

// The joint folds about `hinge`, the limb's own left when it hangs straight down: a
// knee moves forward, an elbow backward. It is made square to the limb.
Limb solveLimb(const Vec3& start,
               const Vec3& target,
               const Vec3& hinge,
               float upperLength,
               float lowerLength,
               bool elbow);
} // namespace Litho::Anim
