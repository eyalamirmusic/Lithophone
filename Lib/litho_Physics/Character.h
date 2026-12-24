#pragma once

#include "Types.h"
#include <memory>

namespace Litho::Physics
{
struct CharacterSettings
{
    float radius = 0.22f;
    float height = 0.95f;
    std::uint32_t tag = 0;

    // m/s^2.
    float acceleration = 40.f;
    float deceleration = 50.f;
    float airControl = 0.35f;

    // Own gravity, heavier than the world's so that a jump is quick and weighty.
    float jumpApex = 0.9f;
    float riseGravity = 18.f;
    float fallGravity = 24.f;
    float coyoteTime = 0.1f;
    float jumpBuffer = 0.12f;

    float maxSlopeDegrees = 50.f;
    float stepHeight = 0.25f;

    // Weight on whatever it stands on, and the largest push, in N.
    float mass = 20.f;
    float pushForce = 650.f;

    // Extra speed for a loose rock it runs into, as a share of its own speed.
    // Rocks over 3 kg get less.
    float kickForward = 0.8f;
    float kickLift = 0.3f;
};

class Character
{
public:
    struct Native;

    explicit Character(std::unique_ptr<Native> nativeToUse);
    ~Character();

    Character(const Character&) = delete;
    Character& operator=(const Character&) = delete;

    // Metres per second along the ground; y is ignored. Holds until changed.
    void setMoveInput(const Vec3& desiredHorizontalVelocity);
    void jump();
    void teleport(const Vec3& position);

    // The point on the ground under the feet.
    Vec3 position() const;

    // The same with the jumps of steps and ledges eased out: draw this one.
    Vec3 smoothedPosition() const;

    Vec3 velocity() const;
    bool grounded() const;

    // Straight up while airborne.
    Vec3 groundNormal() const;

    // The last ground touched.
    std::uint32_t groundTag() const;

    Native& getNative() { return *native; }

private:
    std::unique_ptr<Native> native;
};
} // namespace Litho::Physics
