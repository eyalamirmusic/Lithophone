#pragma once

#include <litho_Anim/Animator.h>
#include <litho_Core/Terrain.h>

// Plain data: how Pip looks as of one step, and what his feet did in it.
namespace Litho
{
struct PipPose
{
    // One for each Anim::Joint, local to its parent. The root's is in the world.
    Anim::Pose joints;

    Vec3 lantern;
    Vec3 malletFace;
    float facingYaw = 0.f;

    // About 0.85 at rest, and 0 in the middle of a blink.
    float eyeGlow = 0.f;
};

struct Footfall
{
    enum class Kind
    {
        Step,
        TakeOff,
        Landing
    };

    Kind kind = Kind::Step;
    Vec3 position;
    Surface surface = Surface::Grass;

    // 0 to 1.
    float intensity = 0.f;
};
} // namespace Litho
