#pragma once

#include "Settings.h"
#include "Spring.h"
#include "View.h"

namespace Litho::Camera
{
class Shake
{
public:
    void add(float amount);
    void update(const ShakeSettings& settings, float dt);
    View applyTo(const ShakeSettings& settings, const View& view) const;

private:
    float trauma = 0.f;

    // Follows trauma closely, so a strike does not jolt a single frame.
    Spring<float> felt;
    float time = 0.f;
};
} // namespace Litho::Camera
