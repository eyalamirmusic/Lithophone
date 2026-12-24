#pragma once

#include <eacp/Core/Maths/Maths.h>

#include <cmath>

namespace Litho
{
using eacp::Maths::Mat4;
using eacp::Maths::Quat;
using eacp::Maths::TRS;
using eacp::Maths::Vec2;
using eacp::Maths::Vec3;
using eacp::Maths::Vec4;

using eacp::Maths::cross;
using eacp::Maths::distance;
using eacp::Maths::dot;
using eacp::Maths::length;
using eacp::Maths::lengthSquared;
using eacp::Maths::nearlyEqual;
using eacp::Maths::normalize;
using eacp::Maths::slerp;

using eacp::Maths::halfPi;
using eacp::Maths::pi;
using eacp::Maths::twoPi;

// Floating point only: radians(90.f), degrees(halfPi).
using eacp::Maths::degrees;
using eacp::Maths::radians;

using eacp::Maths::lerp;

constexpr float lerp(float from, float to, float amount)
{
    return from + (to - from) * amount;
}

constexpr float saturate(float value)
{
    return value < 0.f ? 0.f : value > 1.f ? 1.f : value;
}

// 0 at low, 1 at high, clamped, with flat ends. low must be below high.
constexpr float smoothstep(float low, float high, float value)
{
    auto t = saturate((value - low) / (high - low));
    return t * t * (3.f - 2.f * t);
}

// Not clamped.
constexpr float
    remap(float value, float fromLow, float fromHigh, float toLow, float toHigh)
{
    return toLow + (toHigh - toLow) * (value - fromLow) / (fromHigh - fromLow);
}

constexpr float remapClamped(
    float value, float fromLow, float fromHigh, float toLow, float toHigh)
{
    return lerp(toLow, toHigh, saturate((value - fromLow) / (fromHigh - fromLow)));
}

// The share of the remaining distance to cover this step.
inline float approachAmount(float ratePerSecond, float dt)
{
    return 1.f - std::exp(-ratePerSecond * dt);
}

// Exponential approach, the same at any frame rate. Works on float and Vec2..4.
template <typename T>
T approach(const T& current, const T& target, float ratePerSecond, float dt)
{
    return lerp(current, target, approachAmount(ratePerSecond, dt));
}

// The signed difference wrapped to [-pi, pi].
inline float angleDifference(float from, float to)
{
    return std::remainder(to - from, twoPi);
}

// Takes the shorter way round.
inline float
    approachAngle(float current, float target, float ratePerSecond, float dt)
{
    return current
           + angleDifference(current, target) * approachAmount(ratePerSecond, dt);
}

// Azimuth is measured from +X (east) toward +Z (south).
inline Vec3 fromAzimuth(float azimuthRadians, float radius, float y = 0.f)
{
    return {radius * std::cos(azimuthRadians), y, radius * std::sin(azimuthRadians)};
}

inline float azimuthOf(const Vec3& position)
{
    return std::atan2(position.z, position.x);
}

// Cubic through (x0, y0) and (x1, y1) with the given slopes; not clamped.
constexpr float hermite(float x,
                        float x0,
                        float y0,
                        float slope0,
                        float x1,
                        float y1,
                        float slope1)
{
    auto width = x1 - x0;
    auto t = (x - x0) / width;
    auto s = 1.f - t;

    return s * s * ((1.f + 2.f * t) * y0 + t * width * slope0)
           + t * t * ((3.f - 2.f * t) * y1 - s * width * slope1);
}
} // namespace Litho
