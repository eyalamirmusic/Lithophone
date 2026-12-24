#pragma once

#include "Chain.h"
#include "Face.h"
#include "Gait.h"
#include "RigSpec.h"

#include <array>
#include <optional>
#include <span>
#include <vector>

namespace Litho::Anim
{
struct AnimatorSettings
{
    Ground ground = [](float, float) { return GroundPoint {}; };
    std::uint64_t seed = 1;

    // Radians per second, on the move and on the spot.
    float turnRate = 11.f;
    float turnRateStanding = 6.f;
};

struct AnimatorInput
{
    // The point under the feet, from the physics character; it rises in a jump.
    Vec3 position;
    Vec3 velocity;
    bool grounded = true;
    std::optional<Vec3> lookAt = {};
};

enum class EventType
{
    FootDownLeft,
    FootDownRight,
    TakeOff,
    Landing,
    StrikeImpact
};

struct Event
{
    EventType type = EventType::FootDownLeft;
    Vec3 position;

    // 0 to 1.
    float intensity = 0.f;
};

using Pose = std::array<TRS, (std::size_t) jointCount>;

// Pip's whole performance, computed. Call update() once per simulation step, at
// any rate; it substeps, and the same calls always give the same poses.
class Animator
{
public:
    using Input = AnimatorInput;

    // From startStrike() to the impact, and to the end of the follow-through.
    static constexpr auto strikeImpactTime = 0.20f;
    static constexpr auto strikeDuration = 0.54f;

    // The furthest Pip leaps from where the physics character is to land a
    // strike. The leap is visual and goes back afterwards.
    static constexpr auto longestLunge = 0.85f;

    explicit Animator(AnimatorSettings settingsToUse = {});

    Animator(const Animator&) = delete;
    Animator& operator=(const Animator&) = delete;

    // Standing still there, with nothing going on.
    void reset(const Vec3& position, float yaw);
    void update(const Input& input, float dt);

    // The point on the surface the mallet's face should hit. Restarting during a
    // follow-through is fine.
    void startStrike(const Vec3& targetPoint);
    void celebrate();
    void startle();

    // Attentive, and turned toward the point when standing. No point ends it.
    void setListening(const std::optional<Vec3>& point);

    // Turns there when standing, and nothing else.
    void setFacing(const std::optional<Vec3>& point) { facingTo = point; }

    // Changes of face go through a blink.
    void setMood(Mood moodToUse);

    // Local to the parents. worldMatrix() is their product.
    const Pose& localPose() const { return locals; }
    const Mat4& worldMatrix(Joint joint) const { return worlds[(std::size_t) joint]; }
    Vec3 worldPosition(Joint joint) const;

    Vec3 lanternPosition() const { return worldPosition(Joint::Lantern); }

    // The middle of the head, and of the face that hits.
    Vec3 malletHeadPosition() const;
    Vec3 malletFacePosition() const;

    float eyeGlow() const { return face.glow(); }
    float facingYaw() const { return yaw; }
    bool striking() const { return strike.active; }
    bool airborne() const { return inAir; }

    bool footPlanted(Side side) const { return gait.planted(side); }

    // Valid until the next update.
    std::span<const Event> events() const { return eventList; }

private:
    struct Placed
    {
        Vec3 position;
        Quat rotation;
        Vec3 scale {1.f, 1.f, 1.f};
    };

    struct Grip
    {
        Vec3 position;
        Quat rotation;
    };

    struct Strike
    {
        bool active = false;
        bool hit = false;
        float time = 10.f;
        Vec3 target;
        Vec3 direction {0.f, 0.f, 1.f};
        float fromYaw = 0.f;
        Vec3 fromLunge;
        Vec3 lunge;

        // In the space of the feet and the facing.
        Grip from;
        Grip impact;
        float twistLeft = 0.f;
        float pitchLeft = 0.f;
        Vec3 shiftLeft;
    };

    struct ArmShape
    {
        void blend(const ArmShape& other, float amount);

        // Forward swing, away from the body, and the elbow's bend.
        Vec3 angles;
        float inward = 0.f;
        float wrist = 0.f;
    };

    // How far into each beat of celebrating and startling Pip is.
    struct Reaction
    {
        float back = 0.f;
        float cheer = 0.f;
        float crouch = 0.f;
        float flinch = 0.f;
    };

    struct Idle
    {
        float swayTimer = 1.5f;
        float sway = 0.f;
        float glanceTimer = 2.f;
        Vec2 glance;
        bool glancing = false;
        float fidgetTimer = 9.f;
        float fidgetTime = 10.f;
    };

    struct Layers
    {
        float twist = 0.f;
        float pitch = 0.f;
        float roll = 0.f;
        float side = 0.f;
        float pelvisTwist = 0.f;
        float pelvisRoll = 0.f;
        float headPitch = 0.f;
        float headRoll = 0.f;
        Vec2 glance;
        float crouch = 0.f;

        // The antenna's; negative perks it up.
        float droop = 0.f;
        ArmShape left;
        ArmShape right;
    };

    void step(const Input& input, float dt);
    void readGround(const Input& input, float dt);
    void updateMoods(float dt);
    void updateReaction(float dt);
    float reactionHop() const;
    void updateStrike(const Input& input, float dt);
    void updateFacing(const Input& input, float dt);
    void updateIdle(float dt);
    void updateGait(float dt);
    void updateSprings(float dt);
    void settle();
    EyeShape eyes() const;

    Layers makeLayers() const;
    void addGaitLayer(Layers& layers) const;
    void addMoodLayer(Layers& layers) const;
    void addIdleLayer(Layers& layers) const;
    void addActionLayer(Layers& layers) const;

    void fitPelvis(const Layers& layers, float dt);
    void placeBody(const Layers& layers, const Vec3& shift);
    void placeHead(const Input& input, const Layers& layers, float dt);
    void placeArms(const Layers& layers, float dt);
    void placeLegs(float dt);
    Vec3 steadied(std::size_t limb, const Vec3& along, const Vec3& hinge, float dt);
    void placeChains(const Layers& layers, float dt);

    float strikeTwist() const;
    float strikePitch() const;
    float strikeGripWeight() const;
    Grip impactGrip() const;
    Grip strikeGrip() const;
    Vec3 wristFor(const Grip& grip) const;
    Quat handFor(const Grip& grip) const;
    Vec3 strikeShift() const;
    void finishSwing();
    Vec3 shoulder(Side side) const;
    Vec3 hip(Side side) const;

    Placed& at(Joint joint) { return placed[(std::size_t) joint]; }
    const Placed& at(Joint joint) const { return placed[(std::size_t) joint]; }
    void place(Joint joint, const Vec3& position, const Quat& rotation);
    void addEvent(EventType type, const Vec3& position, float intensity);
    void compose();

    AnimatorSettings settings;
    Random random;
    Gait gait;
    Face face;
    Chain antenna {antennaCount, dimensions.antennaSegment, 0.75f};
    Chain scarf {scarfCount, dimensions.scarfSegment, 0.85f};

    std::array<Placed, (std::size_t) jointCount> placed;
    Pose locals;
    std::array<Mat4, (std::size_t) jointCount> worlds;
    std::vector<Event> eventList;

    std::optional<Vec3> lastPosition;
    double clock = 0.0;

    // Where Pip is drawn: the physics position, plus lunges, hops and smoothing.
    Vec3 base;
    Vec3 baseVelocity;
    Vec3 smoothVelocity;
    Vec3 travel;
    Vec3 acceleration;
    Vec3 lunge;
    Vec3 lungeVelocity;
    float hop = 0.f;
    float hopVelocity = 0.f;
    float stepLag = 0.f;
    float groundOffset = 0.f;

    bool inAir = false;
    bool physicsAir = false;
    float airTime = 0.f;
    float fallSpeed = 0.f;
    float timeToLand = 10.f;

    float yaw = 0.f;
    float yawVelocity = 0.f;

    Mood mood = Mood::Neutral;
    std::array<float, moodCount> moods {1.f, 0.f, 0.f, 0.f, 0.f};
    std::optional<Vec3> facingTo;
    std::optional<Vec3> listeningTo;
    float listening = 0.f;
    float celebrateTime = 10.f;
    float startleTime = 10.f;

    // Eased, so that restarting either one midway does not jump.
    Reaction reaction;
    float hopLeft = 0.f;
    Strike strike;
    Idle idle;

    Spring<float> squash;
    Spring<float> dip;
    Spring<float> reachDrop;
    Spring<Vec3> lean;
    Spring<Vec3> weight;
    Spring<Vec3> dangle;
    Spring<Vec3> look;
    std::array<Spring<Vec3>, 2> arms;

    // Inward turn of the forearm, and the wrist's pitch.
    std::array<Vec2, 2> hands;
    float elbowBlend = 0.f;

    // The arms' and then the legs', relative to the facing.
    std::array<Vec3, 4> hinges {};
    Vec3 lastShift;

    // Cosines of the cycle: left foot ahead, weight on the left, middle of a stance.
    Vec3 cycleSwing;
    float flutterPhase = 0.f;
    std::array<Vec3, scarfCount> scarfAcross {};};
} // namespace Litho::Anim
