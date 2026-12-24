#pragma once

#include "Focus.h"
#include "Settings.h"
#include "Spring.h"
#include "View.h"

namespace Litho::Camera
{
class FollowCamera
{
public:
    void reset(const Settings& settings, const Target& target, float yaw);

    void update(const Settings& settings,
                const Target& target,
                const LookInput& look,
                const Focus& focus,
                float dt);

    View view(const Settings& settings) const;

private:
    void steer(const Settings& settings, const LookInput& look, float dt);
    void turnTowardFocus(const Settings& settings, const Focus& focus, float dt);
    void driftBehind(const Settings& settings, const Target& target, float dt);
    void move(const Settings& settings, const Target& target, float dt);
    void fitArm(const Settings& settings, float dt);
    Vec3 pivot(const Settings& settings) const;

    Spring<float> yaw;
    Spring<float> pitch;
    float yawGoal = 0.f;
    float pitchGoal = 0.f;
    float sinceSteered = 0.f;

    Spring<Vec3> anchor;
    Spring<float> anchorHeight;
    Spring<Vec3> lookAhead;
    Spring<float> verticalRate;
    Spring<float> arm;
    Spring<float> fov;

    Spring<Vec3> focusPoint;
    Spring<float> focusAmount;
    Spring<float> pan;
};
} // namespace Litho::Camera
