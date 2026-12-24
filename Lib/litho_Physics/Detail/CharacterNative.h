#pragma once

#include "../Character.h"
#include "ContactLog.h"
#include "JoltCommon.h"
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Character/CharacterVirtual.h>
#include <Jolt/Physics/PhysicsSystem.h>

namespace Litho::Physics
{
struct Character::Native final : JPH::CharacterContactListener
{
    Native(const CharacterSettings& settingsToUse,
           const Vec3& start,
           JPH::PhysicsSystem& systemToUse,
           JPH::TempAllocator& allocatorToUse,
           ContactLog& contactsToUse);

    void step(float dt);
    void teleport(const Vec3& position);

    void OnContactAdded(const JPH::CharacterVirtual*,
                        const JPH::CharacterContact& contact,
                        JPH::CharacterContactSettings&) override;

    void OnContactPersisted(const JPH::CharacterVirtual*,
                            const JPH::CharacterContact& contact,
                            JPH::CharacterContactSettings&) override;

    CharacterSettings settings;
    JPH::PhysicsSystem& system;
    JPH::TempAllocator& allocator;
    ContactLog& contacts;
    JPH::Ref<JPH::CharacterVirtual> character;

    Vec3 input;
    Vec3 velocity;
    Vec3 normal {0.f, 1.f, 0.f};
    float stepOffset = 0.f;
    std::uint32_t groundTag = 0;
    bool grounded = false;
    float bufferLeft = 0.f;

private:
    struct Kick
    {
        JPH::BodyID body;
        Vec3 impulse;
    };

    Vec3 walk(float dt);
    Vec3 fall(float dt);
    Vec3 slide(float dt, const Vec3& steepNormal);
    void move(const Vec3& commanded, float dt);
    void absorbCollision(const Vec3& commanded, const Vec3& achieved);
    void updateGround(float dt);
    void refreshContacts();
    void hit(const JPH::CharacterContact& contact);
    void applyKicks();

    bool startsJump() const;
    bool isPushingRock() const;
    bool isMountingLedge() const;

    // Speed along the ground, stored as a horizontal vector of that length.
    Vec3 planar;
    float vertical = 0.f;
    Vec3 carried;
    float coyoteLeft = 0.f;
    bool mounting = false;
    std::vector<Kick> kicks;
};
} // namespace Litho::Physics
