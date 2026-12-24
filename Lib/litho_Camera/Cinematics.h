#pragma once

#include "Focus.h"
#include "Settings.h"
#include "Spring.h"
#include "View.h"

namespace Litho::Camera
{
// The radius, or less where a move about the Heart would else meet the tree.
float insideTree(const Settings& settings, float azimuth, float radius);

class TitleOrbit
{
public:
    void reset(float newAzimuth);
    void update(const Settings& settings, float dt);
    View view(const Settings& settings) const;

private:
    float azimuth = 0.f;
};

// Pip's introduction, drifting slowly closer.
class Portrait
{
public:
    void reset(const Target& target);
    void update(const Target& target, float dt);
    View view(const Settings& settings) const;

private:
    Target pip;
    float time = 0.f;
};

// While the stones sing: leans toward each one instead of turning to it.
class Overlook
{
public:
    // The yaw tells which side to look from when Pip stands by the Heart.
    void reset(const Settings& settings, const Target& target, float currentYaw);
    void update(const Settings& settings,
                const Target& target,
                const LookInput& look,
                const Focus& focus,
                float dt);
    View view(const Settings& settings) const;

private:
    struct Place
    {
        float azimuth = 0.f;
        float radius = 0.f;
    };

    Place placeFor(const Settings& settings) const;
    Vec3 eye(const Settings& settings) const;
    float pitchFor(const Settings& settings) const;

    Vec3 pip;
    Spring<float> azimuth;
    Spring<float> radius;
    Spring<float> pitch;
    Spring<float> lean;
    float nudgeYawGoal = 0.f;
    float nudgePitchGoal = 0.f;
    Spring<float> nudgeYaw;
    Spring<float> nudgePitch;
};

// From the west, looking at the sunrise past the Heart, with Pip in the frame.
class FinaleCrane
{
public:
    // A side of 1 is to the right of the line from the Heart to the sunrise, -1 to
    // its left; without one it is picked.
    void reset(const Settings& settings,
               const Target& target,
               std::optional<float> sideToUse = {});
    void update(const Settings& settings,
                const Target& target,
                const LookInput& look,
                float dt);
    View view(const Settings& settings) const;

private:
    struct Framing
    {
        Vec3 eye;
        float yaw = 0.f;
        float pitch = 0.f;
    };

    Framing frame(const Settings& settings) const;
    float clearSide(const Settings& settings, float pipSide) const;
    bool isOnTheTreesSide(const Settings& settings) const;

    float time = 0.f;
    float side = 1.f;
    Spring<Vec3> pip;
    Spring<float> yaw;
    Spring<float> pitch;
    float nudgeYawGoal = 0.f;
    float nudgePitchGoal = 0.f;
    Spring<float> nudgeYaw;
    Spring<float> nudgePitch;
};
} // namespace Litho::Camera
