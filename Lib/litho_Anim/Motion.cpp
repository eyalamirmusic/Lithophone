#include "Motion.h"

namespace Litho::Anim
{
namespace
{
Vec3 anySquareTo(const Vec3& axis)
{
    auto other =
        std::abs(axis.x) < 0.7f ? Vec3 {1.f, 0.f, 0.f} : Vec3 {0.f, 0.f, 1.f};
    return normalize(other - axis * dot(other, axis));
}

Quat fromAxes(const Vec3& x, const Vec3& y, const Vec3& z)
{
    auto matrix = Mat4 {};
    matrix.setColumn(0, {x.x, x.y, x.z, 0.f});
    matrix.setColumn(1, {y.x, y.y, y.z, 0.f});
    matrix.setColumn(2, {z.x, z.y, z.z, 0.f});
    return normalize(Quat::fromMat4(matrix));
}
} // namespace

Quat fromXY(const Vec3& x, const Vec3& y)
{
    auto axisY = normalizeOr(y, up);
    auto axisX = normalizeOr(x - axisY * dot(x, axisY), anySquareTo(axisY));
    return fromAxes(axisX, axisY, cross(axisX, axisY));
}

Quat fromYZ(const Vec3& y, const Vec3& z)
{
    auto axisY = normalizeOr(y, up);
    auto axisZ = normalizeOr(z - axisY * dot(z, axisY), anySquareTo(axisY));
    return fromAxes(cross(axisY, axisZ), axisY, axisZ);
}

float evaluate(std::initializer_list<Key> keys, float time)
{
    auto previous = *keys.begin();

    if (time <= previous.time)
        return previous.value;

    for (auto& key: keys)
    {
        if (time < key.time)
            return lerp(previous.value,
                        key.value,
                        smoothstep(previous.time, key.time, time));

        previous = key;
    }

    return previous.value;
}

Limb solveLimb(const Vec3& start,
               const Vec3& target,
               const Vec3& hinge,
               float upperLength,
               float lowerLength,
               bool elbow)
{
    auto along = normalizeOr(target - start, {0.f, -1.f, 0.f});
    auto longest = (upperLength + lowerLength) * 0.9995f;
    auto shortest = std::abs(upperLength - lowerLength) + 0.03f;
    auto span = std::clamp(distance(start, target), shortest, longest);

    auto axis = normalizeOr(hinge - along * dot(hinge, along), anySquareTo(along));
    auto outward = cross(along, axis) * (elbow ? -1.f : 1.f);

    auto reach =
        (span * span + upperLength * upperLength - lowerLength * lowerLength)
        / (2.f * span);
    auto offset = std::sqrt(std::max(upperLength * upperLength - reach * reach, 0.f));

    auto limb = Limb {};
    limb.middle = start + along * reach + outward * offset;
    limb.end = start + along * span;
    limb.upper = fromXY(axis, start - limb.middle);
    limb.lower = fromXY(axis, limb.middle - limb.end);
    return limb;
}
} // namespace Litho::Anim
