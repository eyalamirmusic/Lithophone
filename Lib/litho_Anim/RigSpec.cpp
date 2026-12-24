#include "RigSpec.h"

#include <cmath>

namespace Litho::Anim
{
using EACPModels::Quat;
using EACPModels::TRS;
using EACPModels::Vec3;

namespace
{
struct JointInfo
{
    std::string_view name;
    Joint parent = Joint::Count;
};

constexpr JointInfo joints[] = {
    {"pip.root", Joint::Count},
    {"pip.pelvis", Joint::Root},
    {"pip.body", Joint::Pelvis},
    {"pip.lantern", Joint::Body},
    {"pip.head", Joint::Body},
    {"pip.eye.L", Joint::Head},
    {"pip.eye.R", Joint::Head},
    {"pip.antenna.0", Joint::Head},
    {"pip.antenna.1", Joint::Antenna0},
    {"pip.antenna.2", Joint::Antenna1},
    {"pip.arm.L.upper", Joint::Body},
    {"pip.arm.L.lower", Joint::ArmUpperL},
    {"pip.arm.L.hand", Joint::ArmLowerL},
    {"pip.arm.R.upper", Joint::Body},
    {"pip.arm.R.lower", Joint::ArmUpperR},
    {"pip.arm.R.hand", Joint::ArmLowerR},
    {"pip.mallet", Joint::HandR},
    {"pip.leg.L.upper", Joint::Pelvis},
    {"pip.leg.L.lower", Joint::LegUpperL},
    {"pip.leg.L.foot", Joint::LegLowerL},
    {"pip.leg.R.upper", Joint::Pelvis},
    {"pip.leg.R.lower", Joint::LegUpperR},
    {"pip.leg.R.foot", Joint::LegLowerR},
    {"pip.scarf.0", Joint::Body},
    {"pip.scarf.1", Joint::Scarf0},
    {"pip.scarf.2", Joint::Scarf1},
    {"pip.scarf.3", Joint::Scarf2},
    {"pip.scarf.4", Joint::Scarf3},
    {"pip.scarf.5", Joint::Scarf4},
    {"pip.scarf.6", Joint::Scarf5},
    {"pip.scarf.7", Joint::Scarf6},
};

static_assert(std::size(joints) == (std::size_t) jointCount);

TRS at(const Vec3& position, const Quat& rotation = {})
{
    return {.translation = position, .rotation = rotation};
}

Vec3 mirrored(const Vec3& offset, Side side)
{
    return {offset.x * sideSign(side), offset.y, offset.z};
}

Quat pitch(float radians)
{
    return Quat::fromAxisAngle({1.f, 0.f, 0.f}, radians);
}

// How far the thigh leans forward so that the soles rest on the ground.
float standingBend()
{
    auto& d = dimensions;
    auto span = d.pelvisHeight + d.hipOffset.y - d.ankleHeight;
    return std::acos(span / d.legLength());
}
} // namespace

std::string_view name(Joint joint)
{
    return joints[(int) joint].name;
}

Joint parent(Joint joint)
{
    return joints[(int) joint].parent;
}

TRS bindLocal(Joint joint)
{
    auto& d = dimensions;

    switch (joint)
    {
        case Joint::Pelvis:
            return at({0.f, d.pelvisHeight, 0.f});
        case Joint::Body:
            return at(d.bodyPivot);
        case Joint::Lantern:
            return at(d.lanternOffset);
        case Joint::Head:
            return at(d.neckOffset);
        case Joint::EyeL:
            return at(d.eyeOffset, Quat::fromAxisAngle({0.f, 1.f, 0.f}, d.eyeYaw));
        case Joint::EyeR:
            return at(mirrored(d.eyeOffset, Side::Right),
                      Quat::fromAxisAngle({0.f, 1.f, 0.f}, -d.eyeYaw));
        case Joint::Antenna0:
            return at(d.antennaOffset);
        case Joint::Antenna1:
        case Joint::Antenna2:
            return at({0.f, d.antennaSegment, 0.f});
        case Joint::ArmUpperL:
            return at(d.shoulderOffset);
        case Joint::ArmUpperR:
            return at(mirrored(d.shoulderOffset, Side::Right));
        case Joint::ArmLowerL:
        case Joint::ArmLowerR:
            return at({0.f, -d.armUpper, 0.f});
        case Joint::HandL:
        case Joint::HandR:
            return at({0.f, -d.armLower, 0.f});
        case Joint::Mallet:
            return at(d.gripOffset, pitch(d.malletPitch));
        case Joint::LegUpperL:
            return at(d.hipOffset, pitch(-standingBend()));
        case Joint::LegUpperR:
            return at(mirrored(d.hipOffset, Side::Right), pitch(-standingBend()));
        case Joint::LegLowerL:
        case Joint::LegLowerR:
            return at({0.f, -d.legUpper, 0.f}, pitch(2.f * standingBend()));
        case Joint::FootL:
        case Joint::FootR:
            return at({0.f, -d.legLower, 0.f}, pitch(-standingBend()));
        case Joint::Scarf0:
            return at(d.scarfOffset, pitch(d.scarfPitch));
        case Joint::Scarf1:
        case Joint::Scarf2:
        case Joint::Scarf3:
        case Joint::Scarf4:
        case Joint::Scarf5:
        case Joint::Scarf6:
        case Joint::Scarf7:
            return at({0.f, -d.scarfSegment, 0.f});
        case Joint::Root:
        case Joint::Count:
            break;
    }

    return {};
}

TRS bindWorld(Joint joint)
{
    if (joint == Joint::Root || joint == Joint::Count)
        return {};

    auto above = bindWorld(parent(joint));
    auto local = bindLocal(joint);
    return {.translation = above.translation + above.rotation * local.translation,
            .rotation = above.rotation * local.rotation};
}
} // namespace Litho::Anim
