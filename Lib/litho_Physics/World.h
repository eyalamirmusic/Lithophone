#pragma once

#include "Character.h"
#include "Shape.h"
#include <memory>
#include <optional>
#include <span>

namespace Litho::Physics
{
// Single-threaded and deterministic: the same calls give the same poses. A shape or
// height field that Jolt rejects throws std::runtime_error.
class World
{
public:
    explicit World(const WorldSettings& settings);
    ~World();

    World(const World&) = delete;
    World& operator=(const World&) = delete;

    BodyId addStatic(const Shape& shape,
                     const Pose& pose,
                     std::uint32_t tag,
                     const SurfaceMaterial& material = {});

    // density in kg per cubic metre.
    BodyId addDynamic(const Shape& shape,
                      const Pose& pose,
                      float density,
                      std::uint32_t tag,
                      const SurfaceMaterial& material = {},
                      const Damping& damping = {});

    // Anchors are world positions at the time of the call.
    ConstraintId addPointConstraint(BodyId body, const Vec3& worldAnchor);

    // An invalid bodyB hangs bodyA from the world.
    ConstraintId addDistanceConstraint(BodyId bodyA,
                                       const Vec3& anchorA,
                                       BodyId bodyB,
                                       const Vec3& anchorB,
                                       float minLength,
                                       float maxLength);

    // At most one character per world; it is stepped inside step().
    Character& createCharacter(const CharacterSettings& settings,
                               const Vec3& position);

    // impulse in N s.
    void applyImpulse(BodyId body, const Vec3& impulse, const Vec3& worldPoint);

    // A shock wave. strength is the speed (m/s) given to an 8 kg body at the centre;
    // it falls to nothing at radius, and heavier bodies get less. upwardBias tilts
    // the push: 0 is straight outward, 1 is 45 degrees up. Ignores the character.
    void applyRadialImpulse(const Vec3& centre,
                            float radius,
                            float strength,
                            float upwardBias);

    void step(float dt);

    Pose pose(BodyId body) const;
    Vec3 linearVelocity(BodyId body) const;
    Vec3 angularVelocity(BodyId body) const;
    float mass(BodyId body) const;
    bool isActive(BodyId body) const;

    // Never hits the character. staticOnly skips the dynamic bodies.
    std::optional<RayHit> raycast(const Vec3& origin,
                                  const Vec3& direction,
                                  float maxDistance,
                                  bool staticOnly = false) const;

    // The notable contacts of the last step, valid until the next one.
    std::span<const Contact> contacts() const;

private:
    struct Native;
    std::unique_ptr<Native> native;
};
} // namespace Litho::Physics
