#include "World.h"

#include "Detail/CharacterNative.h"
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Constraints/DistanceConstraint.h>
#include <Jolt/Physics/Constraints/PointConstraint.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace Litho::Physics
{
namespace
{
constexpr auto scratchBytes = 8 * 1024 * 1024;

// How the shock wave treats mass: see applyRadialImpulse.
constexpr auto shockReferenceMass = 8.f;
constexpr auto shockSpin = 1.5f;

float inverseEffectiveMass(const JPH::Body& body,
                           JPH::RVec3Arg point,
                           JPH::Vec3Arg direction)
{
    if (!body.IsDynamic())
        return 0.f;

    auto arm = JPH::Vec3(point - body.GetCenterOfMassPosition()).Cross(direction);
    return body.GetMotionProperties()->GetInverseMass()
           + body.GetInverseInertia().Multiply3x3(arm).Dot(arm);
}

class ContactReporter final : public JPH::ContactListener
{
public:
    explicit ContactReporter(ContactLog& logToUse)
        : log(logToUse)
    {
    }

    void OnContactAdded(const JPH::Body& a,
                        const JPH::Body& b,
                        const JPH::ContactManifold& manifold,
                        JPH::ContactSettings&) override
    {
        report(a, b, manifold);
    }

    void OnContactPersisted(const JPH::Body& a,
                            const JPH::Body& b,
                            const JPH::ContactManifold& manifold,
                            JPH::ContactSettings&) override
    {
        report(a, b, manifold);
    }

private:
    void report(const JPH::Body& a,
                const JPH::Body& b,
                const JPH::ContactManifold& manifold)
    {
        auto count = manifold.mRelativeContactPointsOn1.size();
        auto sum = JPH::Vec3::sZero();

        for (auto& point: manifold.mRelativeContactPointsOn1)
            sum += point;

        auto position = manifold.mBaseOffset + sum / (float) count;
        auto normal = manifold.mWorldSpaceNormal;
        auto closing = a.GetPointVelocity(position) - b.GetPointVelocity(position);

        auto contact = Contact {};
        contact.speed = closing.Dot(normal);

        if (contact.speed < log.getThreshold())
            return;

        auto inverseMass = inverseEffectiveMass(a, position, normal)
                           + inverseEffectiveMass(b, position, normal);

        contact.tagA = (std::uint32_t) a.GetUserData();
        contact.tagB = (std::uint32_t) b.GetUserData();
        contact.bodyA = fromJolt(a.GetID());
        contact.bodyB = fromJolt(b.GetID());
        contact.position = fromJolt(position);
        contact.normal = fromJolt(normal);
        contact.impulse = inverseMass > 0.f ? contact.speed / inverseMass : 0.f;
        log.add(contact);
    }

    ContactLog& log;
};
} // namespace

struct World::Native
{
    explicit Native(const WorldSettings& settings)
        : contacts(settings.contactThreshold, settings.contactInterval)
        , reporter(contacts)
        , scratch(scratchBytes)
        , jobs(JPH::cMaxPhysicsJobs)
    {
        auto bodies = (JPH::uint) std::max(settings.bodyCapacity, 16);
        system.Init(bodies, 0, bodies * 8, bodies * 4, layers, layerVsLayer, pairs);
        system.SetGravity(toJolt(settings.gravity));
        system.SetContactListener(&reporter);

        if (settings.ground.samplesPerSide > 0)
            addBody(makeHeightField(settings.ground),
                    {},
                    settings.groundTag,
                    settings.groundMaterial,
                    {},
                    false);
    }

    BodyId addBody(const JPH::ShapeRefC& shape,
                   const Pose& pose,
                   std::uint32_t tag,
                   const SurfaceMaterial& material,
                   const Damping& damping,
                   bool dynamic)
    {
        auto motion = dynamic ? JPH::EMotionType::Dynamic : JPH::EMotionType::Static;
        auto options = JPH::BodyCreationSettings(shape.GetPtr(),
                                                 toJolt(pose.position),
                                                 toJolt(pose.rotation),
                                                 motion,
                                                 dynamic ? Layers::moving
                                                         : Layers::fixed);
        options.mUserData = tag;
        options.mFriction = material.friction;
        options.mRestitution = material.restitution;
        options.mLinearDamping = damping.linear;
        options.mAngularDamping = damping.angular;

        // Small rocks must not be knocked through the thin ground.
        options.mMotionQuality = JPH::EMotionQuality::LinearCast;

        auto activation =
            dynamic ? JPH::EActivation::Activate : JPH::EActivation::DontActivate;
        auto id = bodies().CreateAndAddBody(options, activation);

        if (id.IsInvalid())
            throw std::runtime_error("litho_Physics: body capacity exceeded");

        if (dynamic)
            dynamicBodies.push_back(id);

        broadPhaseIsStale = true;
        return fromJolt(id);
    }

    ConstraintId addConstraint(const JPH::TwoBodyConstraintSettings& settings,
                               BodyId a,
                               BodyId b)
    {
        auto* constraint =
            bodies().CreateConstraint(&settings, toJolt(a), toJolt(b));

        if (constraint == nullptr)
            return {};

        system.AddConstraint(constraint);
        bodies().ActivateConstraint(constraint);
        return {constraintCount++};
    }

    JPH::BodyInterface& bodies() { return system.GetBodyInterface(); }

    const JPH::BodyInterface& bodies() const { return system.GetBodyInterface(); }

    void step(float dt)
    {
        if (broadPhaseIsStale)
        {
            system.OptimizeBroadPhase();
            broadPhaseIsStale = false;
        }

        contacts.beginStep(dt);

        if (character != nullptr)
            character->getNative().step(dt);

        system.Update(dt, 1, &scratch, &jobs);
    }

    void shock(JPH::BodyID id,
               const Vec3& centre,
               float radius,
               float strength,
               float upwardBias)
    {
        using namespace eacp::Maths;

        auto offset = fromJolt(bodies().GetCenterOfMassPosition(id)) - centre;
        auto distance = length(offset);

        if (distance >= radius)
            return;

        auto up = Vec3 {0.f, 1.f, 0.f};
        auto outward = distance > 1.0e-3f ? offset / distance : up;
        auto direction = normalize(outward + up * upwardBias);
        auto falloff = 1.f - distance / radius;
        auto massScale = std::cbrt(shockReferenceMass / massOf(id));
        auto speed =
            strength * falloff * falloff * std::clamp(massScale, 0.4f, 1.6f);

        // Rolls outward as if the ground had flicked it.
        auto spin = cross(up, outward) * (speed * shockSpin);
        bodies().AddLinearAndAngularVelocity(
            id, toJolt(direction * speed), toJolt(spin));
    }

    float massOf(JPH::BodyID id) const
    {
        auto lock = JPH::BodyLockRead(system.GetBodyLockInterface(), id);

        if (!lock.Succeeded() || !lock.GetBody().IsDynamic())
            return 0.f;

        return 1.f / lock.GetBody().GetMotionProperties()->GetInverseMass();
    }

    Runtime runtime;
    ContactLog contacts;
    ContactReporter reporter;
    JPH::TempAllocatorImpl scratch;
    JPH::JobSystemSingleThreaded jobs;
    BroadPhaseLayers layers;
    LayerVsBroadPhase layerVsLayer;
    LayerPairs pairs;
    JPH::PhysicsSystem system;
    std::unique_ptr<Character> character;
    std::vector<JPH::BodyID> dynamicBodies;
    int constraintCount = 0;
    bool broadPhaseIsStale = true;
};

World::World(const WorldSettings& settings)
    : native(std::make_unique<Native>(settings))
{
}

World::~World() = default;

BodyId World::addStatic(const Shape& shape,
                        const Pose& pose,
                        std::uint32_t tag,
                        const SurfaceMaterial& material)
{
    return native->addBody(makeShape(shape, 1000.f), pose, tag, material, {}, false);
}

BodyId World::addDynamic(const Shape& shape,
                         const Pose& pose,
                         float density,
                         std::uint32_t tag,
                         const SurfaceMaterial& material,
                         const Damping& damping)
{
    return native->addBody(
        makeShape(shape, density), pose, tag, material, damping, true);
}

ConstraintId World::addPointConstraint(BodyId body, const Vec3& worldAnchor)
{
    auto settings = JPH::PointConstraintSettings {};
    settings.SetEmbedded();
    settings.mPoint1 = toJolt(worldAnchor);
    settings.mPoint2 = toJolt(worldAnchor);
    return native->addConstraint(settings, body, {});
}

ConstraintId World::addDistanceConstraint(BodyId bodyA,
                                          const Vec3& anchorA,
                                          BodyId bodyB,
                                          const Vec3& anchorB,
                                          float minLength,
                                          float maxLength)
{
    auto settings = JPH::DistanceConstraintSettings {};
    settings.SetEmbedded();
    settings.mPoint1 = toJolt(anchorA);
    settings.mPoint2 = toJolt(anchorB);
    settings.mMinDistance = minLength;
    settings.mMaxDistance = maxLength;
    return native->addConstraint(settings, bodyA, bodyB);
}

Character& World::createCharacter(const CharacterSettings& settings,
                                  const Vec3& position)
{
    native->character.reset();
    native->character = std::make_unique<Character>(
        std::make_unique<Character::Native>(settings,
                                            position,
                                            native->system,
                                            native->scratch,
                                            native->contacts));
    return *native->character;
}

void World::applyImpulse(BodyId body, const Vec3& impulse, const Vec3& worldPoint)
{
    native->bodies().AddImpulse(toJolt(body), toJolt(impulse), toJolt(worldPoint));
}

void World::applyRadialImpulse(const Vec3& centre,
                               float radius,
                               float strength,
                               float upwardBias)
{
    for (auto& body: native->dynamicBodies)
        native->shock(body, centre, radius, strength, upwardBias);
}

void World::step(float dt)
{
    native->step(dt);
}

Pose World::pose(BodyId body) const
{
    auto position = JPH::RVec3 {};
    auto rotation = JPH::Quat {};
    native->bodies().GetPositionAndRotation(toJolt(body), position, rotation);
    return {fromJolt(position), fromJolt(rotation)};
}

Vec3 World::linearVelocity(BodyId body) const
{
    return fromJolt(native->bodies().GetLinearVelocity(toJolt(body)));
}

Vec3 World::angularVelocity(BodyId body) const
{
    return fromJolt(native->bodies().GetAngularVelocity(toJolt(body)));
}

float World::mass(BodyId body) const
{
    return native->massOf(toJolt(body));
}

bool World::isActive(BodyId body) const
{
    return native->bodies().IsActive(toJolt(body));
}

std::optional<RayHit> World::raycast(const Vec3& origin,
                                     const Vec3& direction,
                                     float maxDistance,
                                     bool staticOnly) const
{
    auto unit = eacp::Maths::normalize(direction);
    auto ray = JPH::RRayCast(toJolt(origin), toJolt(unit * maxDistance));
    auto result = JPH::RayCastResult {};
    auto fixedOnly = JPH::SpecifiedObjectLayerFilter(Layers::fixed);
    auto everything = JPH::ObjectLayerFilter {};
    auto& layers = staticOnly ? (const JPH::ObjectLayerFilter&) fixedOnly
                              : (const JPH::ObjectLayerFilter&) everything;

    if (!native->system.GetNarrowPhaseQuery().CastRay(ray, result, {}, layers))
        return {};

    auto lock =
        JPH::BodyLockRead(native->system.GetBodyLockInterface(), result.mBodyID);

    if (!lock.Succeeded())
        return {};

    auto& body = lock.GetBody();
    auto position = ray.GetPointOnRay(result.mFraction);
    auto normal = body.GetWorldSpaceSurfaceNormal(result.mSubShapeID2, position);

    return RayHit {fromJolt(position),
                   fromJolt(normal),
                   result.mFraction * maxDistance,
                   (std::uint32_t) body.GetUserData(),
                   fromJolt(body.GetID())};
}

std::span<const Contact> World::contacts() const
{
    return native->contacts.getContacts();
}
} // namespace Litho::Physics
