#pragma once

// Private to the module: includes Jolt.

#include <Jolt/Jolt.h>

#include "../Shape.h"
#include <Jolt/Physics/Body/BodyID.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayer.h>
#include <Jolt/Physics/Collision/ObjectLayer.h>
#include <Jolt/Physics/Collision/Shape/Shape.h>

namespace Litho::Physics
{
inline JPH::Vec3 toJolt(const Vec3& v)
{
    return {v.x, v.y, v.z};
}

inline JPH::Quat toJolt(const Quat& q)
{
    return JPH::Quat(q.x, q.y, q.z, q.w).Normalized();
}

inline JPH::BodyID toJolt(BodyId id)
{
    return JPH::BodyID(id.value);
}

inline Vec3 fromJolt(JPH::Vec3Arg v)
{
    return {v.GetX(), v.GetY(), v.GetZ()};
}

inline Quat fromJolt(JPH::QuatArg q)
{
    return {q.GetX(), q.GetY(), q.GetZ(), q.GetW()};
}

inline BodyId fromJolt(const JPH::BodyID& id)
{
    return {id.GetIndexAndSequenceNumber()};
}

JPH::ShapeRefC makeShape(const Shape& shape, float density);
JPH::ShapeRefC makeHeightField(const HeightField& field);

namespace Layers
{
constexpr JPH::ObjectLayer fixed = 0;
constexpr JPH::ObjectLayer moving = 1;
} // namespace Layers

class BroadPhaseLayers final : public JPH::BroadPhaseLayerInterface
{
public:
    JPH::uint GetNumBroadPhaseLayers() const override { return 2; }

    JPH::BroadPhaseLayer GetBroadPhaseLayer(JPH::ObjectLayer layer) const override
    {
        return JPH::BroadPhaseLayer((JPH::BroadPhaseLayer::Type) layer);
    }

#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
    const char* GetBroadPhaseLayerName(JPH::BroadPhaseLayer) const override
    {
        return "layer";
    }
#endif
};

class LayerVsBroadPhase final : public JPH::ObjectVsBroadPhaseLayerFilter
{
public:
    bool ShouldCollide(JPH::ObjectLayer layer,
                       JPH::BroadPhaseLayer other) const override
    {
        return layer == Layers::moving
               || other == JPH::BroadPhaseLayer(Layers::moving);
    }
};

class LayerPairs final : public JPH::ObjectLayerPairFilter
{
public:
    bool ShouldCollide(JPH::ObjectLayer a, JPH::ObjectLayer b) const override
    {
        return a == Layers::moving || b == Layers::moving;
    }
};

// Holds Jolt's process-wide setup for as long as any instance lives.
class Runtime
{
public:
    Runtime();
    ~Runtime();

    Runtime(const Runtime&) = delete;
    Runtime& operator=(const Runtime&) = delete;
};
} // namespace Litho::Physics
