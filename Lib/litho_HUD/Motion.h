#pragma once

#include <algorithm>
#include <cmath>
#include <numbers>

namespace Litho::HUD
{
inline float easeOut(float t)
{
    auto left = 1.f - std::clamp(t, 0.f, 1.f);
    return 1.f - left * left * left;
}

inline float easeInOut(float t)
{
    t = std::clamp(t, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

// 0 to 1 and back over a period, starting at 0.
inline float breathe(float time, float period)
{
    return 0.5f - 0.5f * std::cos(time / period * 2.f * std::numbers::pi_v<float>);
}

// Damping 1 settles without overshoot, less overshoots.
struct Spring
{
    void step(float target, float dt, float hertz, float damping)
    {
        constexpr auto longestStep = 1.f / 240.f;
        auto omega = hertz * 2.f * std::numbers::pi_v<float>;
        auto steps = std::max(1, (int) std::ceil(dt / longestStep));
        auto h = dt / (float) steps;

        for (auto i = 0; i < steps; ++i)
        {
            velocity +=
                (omega * omega * (target - value) - 2.f * damping * omega * velocity)
                * h;
            value += velocity * h;
        }
    }

    float value = 0.f;
    float velocity = 0.f;
};

// Something that comes on and leaves, its parts staggered by a delay.
class Presence
{
public:
    void update(bool shouldShow, float dt)
    {
        if (shouldShow && !shown)
            sinceShown = sinceHidden = 0.f;

        shown = shouldShow;
        (shown ? sinceShown : sinceHidden) += dt;
    }

    float entered(float delay, float duration) const
    {
        return std::clamp((sinceShown - delay) / duration, 0.f, 1.f);
    }

    float left(float delay, float duration) const
    {
        return std::clamp((sinceHidden - delay) / duration, 0.f, 1.f);
    }

    bool isShown() const { return shown; }
    float age() const { return sinceShown; }
    bool isGone(float after) const { return !shown && sinceHidden > after; }

private:
    bool shown = false;
    float sinceShown = 0.f;
    float sinceHidden = 1000.f;
};
} // namespace Litho::HUD
