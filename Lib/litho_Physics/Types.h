#pragma once

#include <eacp/Core/Maths/Maths.h>
#include <cstdint>
#include <vector>

namespace Litho::Physics
{
using eacp::Maths::Quat;
using eacp::Maths::Vec3;

struct Pose
{
    Vec3 position;
    Quat rotation;
};

struct BodyId
{
    static constexpr std::uint32_t none = 0xffffffff;

    constexpr bool valid() const { return value != none; }
    bool operator==(const BodyId&) const = default;

    std::uint32_t value = none;
};

struct ConstraintId
{
    constexpr bool valid() const { return value >= 0; }
    bool operator==(const ConstraintId&) const = default;

    int value = -1;
};

struct SurfaceMaterial
{
    float friction = 0.7f;
    float restitution = 0.1f;
};

// Fractions of velocity lost per second.
struct Damping
{
    float linear = 0.05f;
    float angular = 0.25f;
};

// A square grid centred on the origin. heights[row * samplesPerSide + column];
// column 0 is x = -halfExtent, row 0 is z = -halfExtent.
struct HeightField
{
    int samplesPerSide = 0;
    float halfExtent = 0.f;
    std::vector<float> heights;
};

struct WorldSettings
{
    Vec3 gravity {0.f, -9.81f, 0.f};
    HeightField ground;
    std::uint32_t groundTag = 0;
    SurfaceMaterial groundMaterial {0.8f, 0.05f};
    int bodyCapacity = 1024;

    // Contacts closing slower than this (m/s) are not reported. Must stay above
    // the speed gravity adds in one step (0.08 at 120 Hz).
    float contactThreshold = 0.25f;

    // Seconds between two reports for the same pair of bodies.
    float contactInterval = 0.06f;
};

struct Contact
{
    std::uint32_t tagA = 0;
    std::uint32_t tagB = 0;

    // The character has no body: it is always A, with an invalid id.
    BodyId bodyA;
    BodyId bodyB;

    Vec3 position;

    // From A to B.
    Vec3 normal;

    // Closing speed along the normal, m/s.
    float speed = 0.f;

    // Normal impulse that stops that motion, N s: grows with the mass.
    float impulse = 0.f;
};

struct RayHit
{
    Vec3 position;
    Vec3 normal;
    float distance = 0.f;
    std::uint32_t tag = 0;
    BodyId body;
};
} // namespace Litho::Physics
