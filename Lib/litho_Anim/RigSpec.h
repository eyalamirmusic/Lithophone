#pragma once

#include <EACPModels/EACPModels.h>

#include <string_view>

// Pip's skeleton and proportions. The model is built to this file and the Animator
// poses the same joints, so both sides agree by name and by length.
//
// Every joint is a node whose origin is its pivot. In the bind pose Pip stands on
// y = 0, faces +Z and has +X on the left side. Which way a part extends from its
// own origin, in the joint's local space:
//   arms, legs, scarf    along -Y to the next joint, front is +Z
//   feet                 forward +Z, the sole is Dimensions::ankleHeight below
//   antenna              along +Y to the next joint
//   mallet               the handle along +Y, the head's axis along Z, striking +Z
//   eyes                 flat plates in XY, facing +Z
namespace Litho::Anim
{
enum class Joint
{
    Root,
    Pelvis,
    Body,
    Lantern,
    Head,
    EyeL,
    EyeR,
    Antenna0,
    Antenna1,
    Antenna2,
    ArmUpperL,
    ArmLowerL,
    HandL,
    ArmUpperR,
    ArmLowerR,
    HandR,
    Mallet,
    LegUpperL,
    LegLowerL,
    FootL,
    LegUpperR,
    LegLowerR,
    FootR,
    Scarf0,
    Scarf1,
    Scarf2,
    Scarf3,
    Scarf4,
    Scarf5,
    Scarf6,
    Scarf7,
    Count
};

constexpr auto jointCount = (int) Joint::Count;
constexpr auto antennaCount = 3;
constexpr auto scarfCount = 8;

// left is +X.
enum class Side
{
    Left,
    Right
};

constexpr Joint offsetJoint(Joint joint, int amount)
{
    return (Joint) ((int) joint + amount);
}

constexpr Joint antennaJoint(int index)
{
    return offsetJoint(Joint::Antenna0, index);
}

constexpr Joint scarfJoint(int index)
{
    return offsetJoint(Joint::Scarf0, index);
}

constexpr Joint eyeJoint(Side side)
{
    return side == Side::Left ? Joint::EyeL : Joint::EyeR;
}

// The upper arm or leg; the lower part and the hand or foot follow it.
constexpr Joint armJoint(Side side)
{
    return side == Side::Left ? Joint::ArmUpperL : Joint::ArmUpperR;
}

constexpr Joint legJoint(Side side)
{
    return side == Side::Left ? Joint::LegUpperL : Joint::LegUpperR;
}

constexpr Joint footJoint(Side side)
{
    return side == Side::Left ? Joint::FootL : Joint::FootR;
}

// +1 on the left, -1 on the right: the sign of x.
constexpr float sideSign(Side side)
{
    return side == Side::Left ? 1.f : -1.f;
}

// The node name: "pip.leg.L.upper".
std::string_view name(Joint joint);

// Joint::Count for the root. A parent always comes before its children.
Joint parent(Joint joint);

// The rest pose, local to the parent. Scale is always 1.
EACPModels::TRS bindLocal(Joint joint);

// The rest pose in Pip's space: ground under the pelvis at the origin.
EACPModels::TRS bindWorld(Joint joint);

// Metres and radians. Offsets are local to the joint named in the comment.
struct Dimensions
{
    using Vec3 = EACPModels::Vec3;

    float height = 0.95f;

    float pelvisHeight = 0.36f;
    float pelvisRadius = 0.10f;

    // From the pelvis to the waist pivot, where the torso leans and squashes.
    Vec3 bodyPivot {0.f, 0.04f, 0.f};

    // The egg's centre, from the body joint; its size is full extents.
    Vec3 bodyCentre {0.f, 0.04f, 0.f};
    Vec3 bodySize {0.34f, 0.38f, 0.32f};

    // From the body joint. The glass is a dome or disc facing +Z.
    Vec3 lanternOffset {0.f, 0.055f, 0.145f};
    float lanternRadius = 0.065f;
    float lanternDepth = 0.05f;

    // From the body joint to the neck pivot, and from there to the dome's centre.
    Vec3 neckOffset {0.f, 0.20f, 0.f};
    Vec3 headCentre {0.f, 0.15f, 0.f};
    float headRadius = 0.17f;

    // Eye centres from the head joint, x for the left eye, turned outward by
    // eyeYaw; the visor surface behind them must stay under z = eyeOffset.z.
    Vec3 eyeOffset {0.058f, 0.155f, 0.166f};
    float eyeYaw = 0.30f;
    float eyeWidth = 0.050f;
    float eyeHeight = 0.074f;
    float eyeThickness = 0.010f;

    // From the head joint. The bulb is centred on the last segment's tip.
    Vec3 antennaOffset {0.f, 0.315f, -0.02f};
    float antennaSegment = 0.07f;
    float antennaRadius = 0.007f;
    float antennaBulbRadius = 0.022f;

    // From the body joint, x for the left arm.
    Vec3 shoulderOffset {0.19f, 0.16f, 0.f};
    float armUpper = 0.14f;
    float armLower = 0.14f;
    float armRadius = 0.026f;
    float shoulderRadius = 0.042f;

    // From the hand joint (the wrist) to the middle of the fist, where the
    // mallet's joint sits.
    Vec3 gripOffset {0.f, -0.035f, 0.f};
    float handRadius = 0.040f;

    // In the mallet's space the handle runs from y = -malletButt to
    // malletHandle - malletButt; the head is centred at malletHeadOffset.
    float malletHandle = 0.32f;
    float malletButt = 0.06f;
    float malletHandleRadius = 0.012f;
    float malletHeadOffset = 0.26f;
    float malletHeadRadius = 0.052f;
    float malletHeadLength = 0.13f;

    // How far the mallet's +Y tips from the hand's +Y toward its +Z.
    float malletPitch = 1.31f;

    // From the pelvis joint, x for the left leg.
    Vec3 hipOffset {0.09f, 0.f, 0.f};
    float legUpper = 0.17f;
    float legLower = 0.17f;
    float legRadius = 0.032f;
    float hipRadius = 0.046f;

    // The foot joint is the ankle, ankleHeight above the sole.
    float ankleHeight = 0.04f;
    float footHeel = 0.05f;
    float footToe = 0.09f;
    float footWidth = 0.085f;

    // The point of the sole the foot rolls over; it never slides while planted.
    Vec3 footBall {0.f, -0.04f, 0.045f};

    // From the body joint, at the back of the neck.
    Vec3 scarfOffset {0.f, 0.195f, -0.105f};
    float scarfSegment = 0.07f;
    float scarfWidth = 0.09f;

    // The first scarf joint's tilt from straight down toward -Z.
    float scarfPitch = 0.50f;

    constexpr float armLength() const { return armUpper + armLower; }
    constexpr float legLength() const { return legUpper + legLower; }
    constexpr float footLength() const { return footHeel + footToe; }
};

inline constexpr auto dimensions = Dimensions {};
} // namespace Litho::Anim
