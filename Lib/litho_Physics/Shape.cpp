#include "Shape.h"

#include <utility>

namespace Litho::Physics
{
Shape Shape::sphere(float radius)
{
    auto shape = Shape {};
    shape.type = Type::Sphere;
    shape.radius = radius;
    return shape;
}

Shape Shape::box(const Vec3& halfExtents, float rounding)
{
    auto shape = Shape {};
    shape.type = Type::Box;
    shape.halfExtents = halfExtents;
    shape.rounding = rounding;
    return shape;
}

Shape Shape::capsule(float radius, float height)
{
    auto shape = Shape {};
    shape.type = Type::Capsule;
    shape.radius = radius;
    shape.height = height;
    return shape;
}

Shape Shape::cylinder(float radius, float height, float rounding)
{
    auto shape = Shape {};
    shape.type = Type::Cylinder;
    shape.radius = radius;
    shape.height = height;
    shape.rounding = rounding;
    return shape;
}

Shape Shape::convexHull(std::vector<Vec3> points, float rounding)
{
    auto shape = Shape {};
    shape.type = Type::ConvexHull;
    shape.points = std::move(points);
    shape.rounding = rounding;
    return shape;
}
} // namespace Litho::Physics
