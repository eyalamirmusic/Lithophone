#include "Shake.h"

#include <litho_Core/Noise.h>

#include <algorithm>

namespace Litho::Camera
{
void Shake::add(float amount)
{
    trauma = saturate(trauma + amount);
}

void Shake::update(const ShakeSettings& settings, float dt)
{
    trauma = std::max(trauma - dt / settings.seconds, 0.f);
    felt.update(trauma, 50.f, dt);
    time += dt;

    if (trauma == 0.f && felt.value < 0.002f)
    {
        felt.snap(0.f);
        time = 0.f;
    }
}

View Shake::applyTo(const ShakeSettings& settings, const View& view) const
{
    auto strength = felt.value * felt.value;

    if (strength == 0.f)
        return view;

    auto wobble = [&](std::uint32_t seed)
    {
        auto place = Vec2 {time * settings.frequency, 0.37f};
        return std::clamp(noise2(place, seed) * 1.6f, -1.f, 1.f) * strength;
    };

    auto result = view;
    result.yaw += wobble(11) * settings.yaw;
    result.pitch += wobble(12) * settings.pitch;
    result.eye += rightVector(view.yaw) * (wobble(13) * settings.travel);
    result.eye.y += wobble(14) * settings.travel;
    return result;
}
} // namespace Litho::Camera
