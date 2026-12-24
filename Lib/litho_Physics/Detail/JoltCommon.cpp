#include "JoltCommon.h"

#include <Jolt/Core/Factory.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/HeightFieldShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/RegisterTypes.h>
#include <algorithm>
#include <mutex>
#include <stdexcept>
#include <string>

namespace Litho::Physics
{
namespace
{
std::mutex runtimeLock;
int runtimeUsers = 0;

JPH::ShapeRefC create(const JPH::ShapeSettings& settings)
{
    auto result = settings.Create();

    if (result.HasError())
        throw std::runtime_error("litho_Physics: "
                                 + std::string(result.GetError().c_str()));

    return result.Get();
}

JPH::ShapeRefC createConvex(JPH::ConvexShapeSettings& settings, float density)
{
    settings.SetEmbedded();
    settings.SetDensity(density);
    return create(settings);
}
} // namespace

JPH::ShapeRefC makeShape(const Shape& shape, float density)
{
    switch (shape.type)
    {
        case Shape::Type::Sphere:
            break;

        case Shape::Type::Box:
        {
            auto& half = shape.halfExtents;
            auto smallest = std::min({half.x, half.y, half.z});
            auto settings = JPH::BoxShapeSettings(
                toJolt(half), std::clamp(shape.rounding, 0.f, smallest));
            return createConvex(settings, density);
        }

        case Shape::Type::Capsule:
        {
            auto straight = shape.height * 0.5f - shape.radius;

            if (straight <= 0.f)
                break;

            auto settings = JPH::CapsuleShapeSettings(straight, shape.radius);
            return createConvex(settings, density);
        }

        case Shape::Type::Cylinder:
        {
            auto halfHeight = shape.height * 0.5f;
            auto rounding = std::clamp(
                shape.rounding, 0.f, std::min(halfHeight, shape.radius));
            auto settings =
                JPH::CylinderShapeSettings(halfHeight, shape.radius, rounding);
            return createConvex(settings, density);
        }

        case Shape::Type::ConvexHull:
        {
            auto points = JPH::Array<JPH::Vec3> {};

            for (auto& point: shape.points)
                points.push_back(toJolt(point));

            auto settings = JPH::ConvexHullShapeSettings(points, shape.rounding);
            return createConvex(settings, density);
        }
    }

    auto settings = JPH::SphereShapeSettings(shape.radius);
    return createConvex(settings, density);
}

JPH::ShapeRefC makeHeightField(const HeightField& field)
{
    auto side = field.samplesPerSide;

    if (side < 4 || field.heights.size() != (std::size_t) side * (std::size_t) side)
        throw std::runtime_error("litho_Physics: bad height field size");

    auto spacing = 2.f * field.halfExtent / (float) (side - 1);
    auto offset = JPH::Vec3(-field.halfExtent, 0.f, -field.halfExtent);
    auto settings = JPH::HeightFieldShapeSettings(field.heights.data(),
                                                  offset,
                                                  JPH::Vec3(spacing, 1.f, spacing),
                                                  (JPH::uint32) side);
    settings.SetEmbedded();
    return create(settings);
}

Runtime::Runtime()
{
    auto lock = std::scoped_lock {runtimeLock};

    if (runtimeUsers++ > 0)
        return;

    JPH::RegisterDefaultAllocator();
    JPH::Factory::sInstance = new JPH::Factory();
    JPH::RegisterTypes();
}

Runtime::~Runtime()
{
    auto lock = std::scoped_lock {runtimeLock};

    if (--runtimeUsers > 0)
        return;

    JPH::UnregisterTypes();
    delete JPH::Factory::sInstance;
    JPH::Factory::sInstance = nullptr;
}
} // namespace Litho::Physics
