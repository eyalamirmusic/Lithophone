#pragma once

#include <litho_Core/Dawn.h>

#include <array>
#include <cmath>
#include <concepts>

namespace Litho::Look
{
// A value at each of dawn's four resting places, eased between them.
template <typename T>
struct Curve
{
    T at(float dawn) const
    {
        auto [index, amount] = segment(dawn);
        return lerp(keys[index], keys[index + 1], amount);
    }

    // Even in stops rather than in light. The keys must be above zero.
    T atByRatio(float dawn) const
        requires std::same_as<T, float>
    {
        auto [index, amount] = segment(dawn);
        return keys[index] * std::pow(keys[index + 1] / keys[index], amount);
    }

    std::array<T, 4> keys;

private:
    struct Segment
    {
        std::size_t index;
        float amount;
    };

    static Segment segment(float dawn)
    {
        constexpr auto times =
            std::array {Dawn::night, Dawn::glow, Dawn::firstRays, Dawn::sunrise};
        auto t = saturate(dawn);
        auto index = t < times[1] ? 0u : t < times[2] ? 1u : 2u;
        return {index, smoothstep(times[index], times[index + 1], t)};
    }
};

using Scalar = Curve<float>;
using Colour = Curve<Vec3>;
} // namespace Litho::Look
