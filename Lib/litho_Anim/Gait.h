#pragma once

#include "Motion.h"
#include "RigSpec.h"

#include <array>
#include <functional>

namespace Litho::Anim
{
struct GroundPoint
{
    float height = 0.f;
    Vec3 normal {0.f, 1.f, 0.f};
};

using Ground = std::function<GroundPoint(float x, float z)>;

// How the legs cycle at a speed: the share of a cycle each foot stands, and
// cycles per second.
struct Stride
{
    static Stride at(float speed);

    float stanceTime() const { return duty / frequency; }

    float duty = 0.6f;
    float frequency = 1.f;
};

struct FootDown
{
    Side side = Side::Left;
    Vec3 position;
};

struct GaitInput
{
    // Where the body stands or, off the ground, the point under its feet.
    Vec3 position;
    Vec3 velocity;
    float yaw = 0.f;
    float yawVelocity = 0.f;
    bool airborne = false;

    // Until the feet touch, when airborne and falling.
    float timeToLand = 10.f;

    // Added to the ground callback's height: standing on something it misses.
    float groundOffset = 0.f;
};

// Two feet that are each planted, swinging to the next foothold, or hanging in
// the air. advance() moves the cycle; solve() fits them to the final hips.
class Gait
{
public:
    explicit Gait(Ground groundToUse);

    void reset(const Vec3& position, float yaw);
    void advance(const GaitInput& input, float dt);
    void solve(const std::array<Vec3, 2>& hips);

    const Vec3& ankle(Side side) const { return foot(side).ankle; }
    const Quat& rotation(Side side) const { return foot(side).rotation; }
    bool planted(Side side) const { return foot(side).state == State::Planted; }

    // The most the hip over this foot can rise with the leg not quite straight.
    float highestHip(Side side, const Vec3& hip) const;

    // How much of the way through its cycle the left foot is; 0 at touchdown.
    float cycle() const { return phase; }

    // 0 standing, 1 moving, and 0 walking to 1 running; both smoothed.
    float movement() const { return movementAmount; }
    float running() const;
    float smoothedSpeed() const { return speed; }
    Stride stride() const { return Stride::at(speed); }

    // Set by the last advance() or solve(); the caller clears it.
    std::array<bool, 2> touchedDown {};
    Vec3 contact(Side side) const { return foot(side).ball; }

private:
    enum class State
    {
        Planted,
        Swinging,
        Hanging
    };

    struct FlatFoot
    {
        Vec3 ball;
        Vec3 ankle;
        Quat rotation;
    };

    struct Foot
    {
        State state = State::Planted;
        Side side = Side::Left;

        Vec3 ankle;
        Quat rotation;

        Vec3 ball;
        Quat flatRotation;
        float roll = 0.f;

        Vec3 fromAnkle;
        float fromYaw = 0.f;
        Quat fromTilt;
        Vec3 foothold;

        // Unwrapped: its difference from fromYaw is the turn to make.
        float footholdYaw = 0.f;
        float progress = 0.f;
        float duration = 0.2f;
        float lift = 0.05f;

        Spring<Vec3> hang;
    };

    Foot& foot(Side side) { return feet[(int) side]; }
    const Foot& foot(Side side) const { return feet[(int) side]; }

    float phaseOf(Side side) const;
    void alignPhase(Side side, float localPhase);

    FlatFoot flatFoot(const Vec3& ankleOver, float yaw) const;
    Vec3 rolledAnkle(const Foot& foot, float roll) const;
    float standingWidth() const;
    void lift(Foot& foot, float duration, float height);
    void liftForStep(Foot& foot);
    void plant(Foot& foot);

    void startMoving();
    void cycleFeet(float dt);
    void stepInPlace();
    void swing(Foot& foot, float dt);
    void hang(Foot& foot, float dt);
    void solvePlanted(Foot& foot, const Vec3& hip);

    Ground ground;
    std::array<Foot, 2> feet;
    std::array<Vec3, 2> lastHips;
    GaitInput now;
    Vec3 velocity;
    float speed = 0.f;
    float movementAmount = 0.f;
    float phase = 0.f;
    float restTime = 0.f;
    bool moving = false;
};
} // namespace Litho::Anim
