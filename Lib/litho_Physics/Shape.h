#pragma once

#include "Types.h"

namespace Litho::Physics
{
// Centred on the body's origin; capsules and cylinders stand along Y. A hull keeps
// its points where they are, whatever its centre of mass.
struct Shape
{
    enum class Type
    {
        Sphere,
        Box,
        Capsule,
        Cylinder,
        ConvexHull
    };

    static Shape sphere(float radius);
    static Shape box(const Vec3& halfExtents, float rounding = 0.02f);

    // height is the full height, caps included.
    static Shape capsule(float radius, float height);
    static Shape cylinder(float radius, float height, float rounding = 0.005f);
    static Shape convexHull(std::vector<Vec3> points, float rounding = 0.01f);

    Type type = Type::Sphere;
    Vec3 halfExtents;
    float radius = 0.5f;
    float height = 0.f;
    float rounding = 0.f;
    std::vector<Vec3> points;
};
} // namespace Litho::Physics
