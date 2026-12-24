#pragma once

#include "Settings.h"

namespace Litho::Camera
{
// How far the arm can reach from the pivot along a unit direction. It varies
// continuously: an arm nearing an obstacle's edge is already drawing in.
float openArm(const Settings& settings,
              const Vec3& pivot,
              const Vec3& direction,
              float fullLength);

// Raises an eye that is about to cross an obstacle so that it passes over.
Vec3 liftOver(const Settings& settings, const Vec3& eye, float amount);

// The last word on where the eye may be. What it had to move the eye by is
// carried over and eased out, so the eye slides along things and never pops.
class Clearance
{
public:
    Vec3 update(const Settings& settings, const Vec3& wanted, float dt);

private:
    Vec3 correction;
};
} // namespace Litho::Camera
