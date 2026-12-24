#pragma once

#include "View.h"

#include <array>

namespace Litho::Camera
{
// Two views one step apart: where something is and how fast it moves.
struct Motion
{
    View before;
    View now;
    float step = 1.f / 120.f;
};

// The new mode runs live from the start; what separates it from the old view is
// added on and eased to nothing, starting out with the old view's velocity.
class Transition
{
public:
    // Around swings the eye round the centre instead of moving it straight. An
    // arch raises it on the way by up to so much, and brings it down late.
    void begin(const Motion& from,
               const Motion& to,
               float seconds,
               const Vec3& centre,
               bool aroundToUse,
               float archToUse = 0.f,
               bool theLongWay = false);

    View apply(const View& live, float dt);

    bool active() const { return elapsed < duration; }

    // In seconds.
    float remaining() const { return active() ? duration - elapsed : 0.f; }

    // 0 to 1, then stays at 1.
    float progress() const;

private:
    using Channels = std::array<float, 7>;

    static Channels split(const View& view);
    static View join(const Channels& channels);
    static Channels between(const View& from, const View& to);

    Vec3 eyeOffset(float remaining) const;

    Channels offset {};
    Channels offsetVelocity {};

    // From the centre: where the new mode's eye was when the move began, and
    // the swing from there back to the old eye.
    Vec3 landing;
    float swing = 0.f;
    float reach = 0.f;
    float arch = 0.f;
    bool around = false;
    float elapsed = 1.f;
    float duration = 1.f;
};
} // namespace Litho::Camera
