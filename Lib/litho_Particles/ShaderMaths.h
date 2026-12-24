#pragma once

#include <eacp/GPU/GPU.h>

// Shader-language helpers shared by the kernels and the draw programs. Each call
// is inlined where it is made.
namespace Litho::Particles
{
inline eacp::GPU::UInt scramble(const eacp::GPU::UInt& value)
{
    auto mixed = (value ^ (value >> 16u)) * 0x7feb352du;
    mixed = (mixed ^ (mixed >> 15u)) * 0x846ca68bu;
    return mixed ^ (mixed >> 16u);
}

// In [0, 1); the same in a kernel and in a vertex shader, so it is not stored.
inline eacp::GPU::Float randomOf(const eacp::GPU::UInt& serial, unsigned draw)
{
    auto bits = scramble(scramble(serial) + (draw + 1u) * 0xc2b2ae35u);
    return eacp::GPU::toFloat(bits >> 8u) * (1.f / 16777216.f);
}

inline eacp::GPU::Float3 randomDirection(const eacp::GPU::UInt& serial,
                                         unsigned draw)
{
    using namespace eacp::GPU;
    auto z = randomOf(serial, draw) * 2.f - 1.f;
    auto angle = randomOf(serial, draw + 1u) * 6.2831853f;
    auto flat = sqrt(max(1.f - z * z, 0.f));
    return float3(flat * cos(angle), z, flat * sin(angle));
}

// The gradient of value noise in [-1, 1], whose cells are one unit wide.
inline eacp::GPU::Float3 noiseGradient(const eacp::GPU::Float3& place, unsigned salt)
{
    using namespace eacp::GPU;
    auto shifted = place + 4096.f;
    auto cell = floor(shifted);
    auto f = shifted - cell;
    auto u = f * f * f * (f * (f * 6.f - 15.f) + 10.f);
    auto slope = f * f * (f * (f - 2.f) + 1.f) * 30.f;

    auto x = toUInt(cell.x());
    auto y = toUInt(cell.y());
    auto z = toUInt(cell.z());

    auto corner = [&](unsigned i, unsigned j, unsigned k)
    {
        auto bits = scramble(((x + i) * 73856093u) ^ ((y + j) * 19349663u)
                             ^ ((z + k) * 83492791u) ^ (salt * 0x9e3779b9u));
        return toFloat(bits >> 8u) * (2.f / 16777216.f) - 1.f;
    };

    auto a = corner(0, 0, 0);
    auto b = corner(1, 0, 0);
    auto c = corner(0, 1, 0);
    auto d = corner(1, 1, 0);
    auto e = corner(0, 0, 1);
    auto g = corner(1, 0, 1);
    auto h = corner(0, 1, 1);
    auto i = corner(1, 1, 1);

    auto k1 = b - a;
    auto k2 = c - a;
    auto k3 = e - a;
    auto k4 = a - b - c + d;
    auto k5 = a - c - e + h;
    auto k6 = a - b - e + g;
    auto k7 = b + c - a - d + e - g - h + i;

    auto alongX = k1 + k4 * u.y() + k6 * u.z() + k7 * u.y() * u.z();
    auto alongY = k2 + k5 * u.z() + k4 * u.x() + k7 * u.z() * u.x();
    auto alongZ = k3 + k6 * u.x() + k5 * u.y() + k7 * u.x() * u.y();
    return float3(alongX, alongY, alongZ) * slope;
}

// The cross product of two gradients has no divergence, so what drifts on it
// swirls without gathering. Its length is around one.
inline eacp::GPU::Float3 curlNoise(const eacp::GPU::Float3& place, unsigned salt)
{
    return eacp::GPU::cross(noiseGradient(place, salt),
                            noiseGradient(place + 17.3f, salt + 1u));
}
} // namespace Litho::Particles
