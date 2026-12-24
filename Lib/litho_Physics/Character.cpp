#include "Detail/CharacterNative.h"

#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <algorithm>
#include <cmath>

namespace Litho::Physics
{
namespace
{
using eacp::Maths::dot;
using eacp::Maths::length;

constexpr auto up = Vec3 {0.f, 1.f, 0.f};

constexpr auto terminalSpeed = 25.f;
constexpr auto maxSlideSpeed = 7.f;
constexpr auto maxCarrySpeed = 3.f;

// Rising faster than this means a jump, even with the ground still in reach.
constexpr auto liftOffSpeed = 0.1f;

constexpr auto smoothedStepMinimum = 0.03f;
constexpr auto smoothingTime = 0.05f;

constexpr auto kickMinimumSpeed = 1.2f;
constexpr auto kickMassLimit = 3.f;

Vec3 horizontal(const Vec3& v)
{
    return {v.x, 0.f, v.z};
}

Vec3 limited(const Vec3& v, float maximum)
{
    auto size = length(v);
    return size > maximum ? v * (maximum / size) : v;
}

Vec3 approach(const Vec3& from, const Vec3& to, float maximumChange)
{
    return from + limited(to - from, maximumChange);
}

// Turns a horizontal vector into the slope's plane, keeping its heading and length.
Vec3 alongSlope(const Vec3& flat, const Vec3& normal)
{
    auto size = length(flat);

    if (size < 1.0e-5f || normal.y < 0.1f)
        return flat;

    auto tilted = flat - up * (dot(flat, normal) / normal.y);
    return tilted * (size / length(tilted));
}
} // namespace

Character::Native::Native(const CharacterSettings& settingsToUse,
                          const Vec3& start,
                          JPH::PhysicsSystem& systemToUse,
                          JPH::TempAllocator& allocatorToUse,
                          ContactLog& contactsToUse)
    : settings(settingsToUse)
    , system(systemToUse)
    , allocator(allocatorToUse)
    , contacts(contactsToUse)
{
    auto straight = std::max(settings.height * 0.5f - settings.radius, 0.01f);
    auto shape = JPH::Ref<JPH::Shape>(new JPH::RotatedTranslatedShape(
        JPH::Vec3(0.f, straight + settings.radius, 0.f),
        JPH::Quat::sIdentity(),
        new JPH::CapsuleShape(straight, settings.radius)));

    auto options = JPH::Ref(new JPH::CharacterVirtualSettings());
    options->mShape = shape;
    options->mMass = settings.mass;
    options->mMaxStrength = settings.pushForce;
    options->mMaxSlopeAngle = JPH::DegreesToRadians(settings.maxSlopeDegrees);
    options->mSupportingVolume = JPH::Plane(JPH::Vec3::sAxisY(), -settings.radius);

    character = new JPH::CharacterVirtual(
        options, toJolt(start), JPH::Quat::sIdentity(), 0, &system);
    character->SetListener(this);
    teleport(start);
}

void Character::Native::teleport(const Vec3& position)
{
    planar = {};
    vertical = 0.f;
    carried = {};
    velocity = {};
    stepOffset = 0.f;
    bufferLeft = 0.f;
    coyoteLeft = 0.f;

    character->SetLinearVelocity(JPH::Vec3::sZero());
    character->SetPosition(toJolt(position));
    refreshContacts();
    updateGround(0.f);
}

void Character::Native::refreshContacts()
{
    character->RefreshContacts(
        system.GetDefaultBroadPhaseLayerFilter(Layers::moving),
        system.GetDefaultLayerFilter(Layers::moving),
        {},
        {},
        allocator);
}

bool Character::Native::startsJump() const
{
    return bufferLeft > 0.f && coyoteLeft > 0.f;
}

void Character::Native::step(float dt)
{
    character->UpdateGroundVelocity();

    if (startsJump())
    {
        // The half step makes the discrete arc peak at exactly jumpApex.
        auto g = settings.riseGravity;
        vertical = std::sqrt(2.f * g * settings.jumpApex) + g * dt * 0.5f;
        planar += horizontal(carried);
        carried = {};
        grounded = false;
        bufferLeft = 0.f;
        coyoteLeft = 0.f;
    }

    using State = JPH::CharacterBase::EGroundState;
    auto steep = character->GetGroundState() == State::OnSteepGround;

    if (grounded)
        move(walk(dt), dt);
    else if (steep && vertical <= 0.f)
        move(slide(dt, fromJolt(character->GetGroundNormal())), dt);
    else
        move(fall(dt), dt);

    bufferLeft -= dt;
    applyKicks();
}

Vec3 Character::Native::walk(float dt)
{
    auto speedsUp = dot(input, planar) >= dot(planar, planar);
    auto rate = speedsUp ? settings.acceleration : settings.deceleration;
    planar = approach(planar, input, rate * dt);
    vertical = 0.f;

    carried = limited(fromJolt(character->GetGroundVelocity()), maxCarrySpeed);
    velocity = alongSlope(planar, normal) + carried;

    if (mounting)
        return velocity;

    // Pressed into the slope rather than down, so standing still does not creep.
    return velocity - normal * (settings.fallGravity * dt);
}

Vec3 Character::Native::fall(float dt)
{
    auto speedsUp = dot(input, planar) >= dot(planar, planar);
    auto rate = speedsUp ? settings.acceleration : settings.deceleration;
    planar = approach(planar, input, rate * settings.airControl * dt);

    auto gravity = vertical > 0.f ? settings.riseGravity : settings.fallGravity;
    vertical = std::max(vertical - gravity * dt, -terminalSpeed);
    velocity = planar + up * vertical;
    return velocity;
}

Vec3 Character::Native::slide(float dt, const Vec3& steepNormal)
{
    auto wish = input;
    auto outward = horizontal(steepNormal);
    auto outwardSize = length(outward);

    if (outwardSize > 1.0e-4f)
    {
        outward /= outwardSize;
        wish -= outward * std::min(dot(wish, outward), 0.f);
    }

    auto rate = settings.acceleration * settings.airControl * dt;
    auto full = planar + limited(wish, rate) + up * vertical;
    full -= up * (settings.fallGravity * dt);
    full -= steepNormal * std::min(dot(full, steepNormal), 0.f);
    full = limited(full, maxSlideSpeed);

    planar = horizontal(full);
    vertical = full.y;
    velocity = full;
    return full;
}

void Character::Native::move(const Vec3& commanded, float dt)
{
    auto wasGrounded = grounded;
    auto before = fromJolt(character->GetPosition());

    auto options = JPH::CharacterVirtual::ExtendedUpdateSettings {};
    options.mStickToFloorStepDown = JPH::Vec3::sZero();
    options.mWalkStairsStepUp = JPH::Vec3::sZero();

    if (wasGrounded)
    {
        auto reach = settings.stepHeight + character->GetCharacterPadding();
        options.mStickToFloorStepDown = JPH::Vec3(0.f, -reach, 0.f);

        // Loose rocks are for kicking, not for climbing.
        if (!isPushingRock())
            options.mWalkStairsStepUp = JPH::Vec3(0.f, reach, 0.f);
    }

    character->SetLinearVelocity(toJolt(commanded));
    character->ExtendedUpdate(dt,
                              system.GetGravity(),
                              options,
                              system.GetDefaultBroadPhaseLayerFilter(Layers::moving),
                              system.GetDefaultLayerFilter(Layers::moving),
                              {},
                              {},
                              allocator);

    // ExtendedUpdate lets go when climbing; hold on over a crest as well.
    if (wasGrounded && !character->IsSupported())
        character->StickToFloor(
            options.mStickToFloorStepDown,
            system.GetDefaultBroadPhaseLayerFilter(Layers::moving),
            system.GetDefaultLayerFilter(Layers::moving),
            {},
            {},
            allocator);

    auto moved = fromJolt(character->GetPosition()) - before;
    updateGround(dt);

    if (!mounting)
        absorbCollision(commanded, moved / dt);

    stepOffset *= std::exp(-dt / smoothingTime);

    if (wasGrounded && grounded)
    {
        auto jump = moved.y - velocity.y * dt;

        if (std::abs(jump) > smoothedStepMinimum)
            stepOffset -= jump;
    }
}

// Walls, rocks and ceilings take away the speed that they stopped.
void Character::Native::absorbCollision(const Vec3& commanded, const Vec3& achieved)
{
    auto wanted = horizontal(commanded - carried);
    auto got = horizontal(achieved - carried);
    auto wantedSpeed = length(wanted);

    if (length(wanted - got) > 0.05f + 0.1f * wantedSpeed)
    {
        auto speed = length(planar);
        auto slopeScale = wantedSpeed > 0.01f ? speed / wantedSpeed : 1.f;
        planar = limited(got * slopeScale, speed);
    }

    if (vertical > 0.f && achieved.y < vertical * 0.5f)
        vertical = std::max(achieved.y, 0.f);
    else if (vertical < 0.f && achieved.y > vertical * 0.5f)
        vertical = std::min(achieved.y, 0.f);
}

void Character::Native::updateGround(float dt)
{
    using State = JPH::CharacterBase::EGroundState;

    auto state = character->GetGroundState();
    mounting = grounded && state == State::OnSteepGround && isMountingLedge();
    grounded =
        (mounting || state == State::OnGround) && vertical <= liftOffSpeed;

    if (grounded)
    {
        vertical = 0.f;
        coyoteLeft = settings.coyoteTime;
        normal = mounting ? up : fromJolt(character->GetGroundNormal());
        groundTag = (std::uint32_t) character->GetGroundUserData();
        return;
    }

    coyoteLeft -= dt;
    normal = up;
}

// Halfway onto a ledge the capsule rests on its edge, which counts as a steep slope.
// Walkable ground just past the edge, within a step's reach, tells the two apart.
bool Character::Native::isMountingLedge() const
{
    auto ahead = -horizontal(fromJolt(character->GetGroundNormal()));
    auto size = length(ahead);

    if (size < 1.0e-3f || dot(input, ahead) <= 0.f)
        return false;

    auto reach = settings.stepHeight + 0.05f;
    auto feet = fromJolt(character->GetPosition());
    auto start = feet + ahead * ((settings.radius + 0.03f) / size) + up * reach;
    auto ray = JPH::RRayCast(toJolt(start), toJolt(up * -(reach + 0.05f)));
    auto result = JPH::RayCastResult {};

    if (!system.GetNarrowPhaseQuery().CastRay(
            ray, result, {}, JPH::SpecifiedObjectLayerFilter(Layers::fixed)))
        return false;

    auto lock = JPH::BodyLockRead(system.GetBodyLockInterface(), result.mBodyID);
    return lock.Succeeded()
           && !character->IsSlopeTooSteep(lock.GetBody().GetWorldSpaceSurfaceNormal(
               result.mSubShapeID2, ray.GetPointOnRay(result.mFraction)));
}

bool Character::Native::isPushingRock() const
{
    constexpr auto reach = 0.05f;

    for (auto& contact: character->GetActiveContacts())
    {
        auto towards = dot(planar, fromJolt(contact.mContactNormal)) < 0.f;

        if (contact.mMotionTypeB == JPH::EMotionType::Dynamic && towards
            && contact.mDistance < reach
            && character->IsSlopeTooSteep(contact.mSurfaceNormal))
            return true;
    }

    return false;
}

void Character::Native::OnContactAdded(const JPH::CharacterVirtual*,
                                       const JPH::CharacterContact& contact,
                                       JPH::CharacterContactSettings&)
{
    hit(contact);
}

void Character::Native::OnContactPersisted(const JPH::CharacterVirtual*,
                                           const JPH::CharacterContact& contact,
                                           JPH::CharacterContactSettings&)
{
    hit(contact);
}

void Character::Native::hit(const JPH::CharacterContact& contact)
{
    if (contact.mMotionTypeB != JPH::EMotionType::Dynamic)
        return;

    auto direction = -fromJolt(contact.mContactNormal);
    auto approachVelocity =
        fromJolt(character->GetLinearVelocity() - contact.mLinearVelocity);

    auto report = Contact {};
    report.tagA = settings.tag;
    report.tagB = (std::uint32_t) contact.mUserData;
    report.bodyB = fromJolt(contact.mBodyB);
    report.position = fromJolt(contact.mPosition);
    report.normal = direction;
    report.speed = dot(approachVelocity, direction);

    if (report.speed < contacts.getThreshold())
        return;

    auto rockMass = 0.f;

    {
        auto lock = JPH::BodyLockRead(system.GetBodyLockInterface(), contact.mBodyB);

        if (lock.Succeeded())
            rockMass = 1.f / lock.GetBody().GetMotionProperties()->GetInverseMass();
    }

    report.impulse =
        report.speed * rockMass * settings.mass / (rockMass + settings.mass);

    // Even the smallest rocks, met low on the capsule; not one landed on.
    auto fromTheSide = direction.y > -0.85f;

    if (!contacts.add(report) || !fromTheSide || report.speed < kickMinimumSpeed)
        return;

    auto forward = horizontal(direction);
    auto kick = forward * (settings.kickForward / length(forward));
    kick.y = settings.kickLift;
    auto speed = length(horizontal(approachVelocity));
    kicks.push_back(
        {contact.mBodyB, kick * (speed * std::min(rockMass, kickMassLimit))});
}

void Character::Native::applyKicks()
{
    for (auto& kick: kicks)
        system.GetBodyInterface().AddImpulse(kick.body, toJolt(kick.impulse));

    kicks.clear();
}

Character::Character(std::unique_ptr<Native> nativeToUse)
    : native(std::move(nativeToUse))
{
}

Character::~Character() = default;

void Character::setMoveInput(const Vec3& desiredHorizontalVelocity)
{
    native->input = horizontal(desiredHorizontalVelocity);
}

void Character::jump()
{
    native->bufferLeft = native->settings.jumpBuffer;
}

void Character::teleport(const Vec3& position)
{
    native->teleport(position);
}

Vec3 Character::position() const
{
    return fromJolt(native->character->GetPosition());
}

Vec3 Character::smoothedPosition() const
{
    return position() + up * native->stepOffset;
}

Vec3 Character::velocity() const
{
    return native->velocity;
}

bool Character::grounded() const
{
    return native->grounded;
}

Vec3 Character::groundNormal() const
{
    return native->normal;
}

std::uint32_t Character::groundTag() const
{
    return native->groundTag;
}
} // namespace Litho::Physics
