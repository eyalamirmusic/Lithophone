#include "Chain.h"

namespace Litho::Anim
{
namespace
{
constexpr auto iterations = 6;

// Relative to the anchor.
constexpr auto fastest = 8.f;
constexpr auto teleport = 0.3f;

// A segment's, in radians per second.
constexpr auto fastestTurn = 90.f;

// The closest unit direction to `direction` within `most` radians of `axis`.
Vec3 withinCone(const Vec3& direction, const Vec3& axis, float most)
{
    auto cosine = std::clamp(dot(direction, axis), -1.f, 1.f);

    if (cosine >= std::cos(most))
        return direction;

    auto side = normalizeOr(direction - axis * cosine, {});

    if (lengthSquared(side) < 0.5f)
        side = normalizeOr(cross(axis, {0.31f, 0.2f, 0.93f}), up);

    return axis * std::cos(most) + side * std::sin(most);
}
} // namespace

Chain::Chain(int segmentsToUse, float segmentLengthToUse, float sharpestBendToUse)
    : segmentLength(segmentLengthToUse)
    , sharpestBend(sharpestBendToUse)
    , points((std::size_t) segmentsToUse + 1)
    , velocities(points.size())
    , before(points.size())
    , fitted(points.size())
{
    reset({}, {0.f, -1.f, 0.f});
}

void Chain::reset(const Vec3& anchor, const Vec3& direction)
{
    for (auto index = std::size_t {0}; index < points.size(); ++index)
    {
        points[index] = anchor + direction * (segmentLength * (float) index);
        velocities[index] = {};
    }
}

Vec3 Chain::direction(int segment) const
{
    return (point(segment + 1) - point(segment)) * (1.f / segmentLength);
}

void Chain::limitBends(const Vec3& rootDirection, float dt)
{
    auto previous = rootDirection;

    for (auto index = std::size_t {1}; index < points.size(); ++index)
    {
        auto wanted = normalizeOr(points[index] - fitted[index - 1], previous);
        auto direction = withinCone(wanted, previous, sharpestBend);

        // Folded right back, it could unfold to any side: not all at once.
        auto last = normalizeOr(before[index] - before[index - 1], direction);
        direction = withinCone(direction, last, fastestTurn * dt);
        fitted[index] = fitted[index - 1] + direction * segmentLength;
        previous = direction;
    }

    points = fitted;
}

void Chain::update(const Vec3& anchor,
                   const ChainShape& shape,
                   const ChainForces& forces,
                   float dt)
{
    auto moved = anchor - points[0];

    if (length(moved) > teleport)
    {
        for (auto& point: points)
            point += moved;

        moved = {};
    }

    auto anchorVelocity = moved * (1.f / dt);
    auto count = points.size();
    before = points;
    points[0] = anchor;

    auto rest = anchor;
    auto restDirection = shape.direction;

    for (auto index = std::size_t {1}; index < count; ++index)
    {
        auto along = (float) (index - 1) / (float) std::max<std::size_t>(count - 2, 1);
        auto omega = twoPi * lerp(shape.rootFrequency, shape.tipFrequency, along);
        rest += restDirection * segmentLength;
        restDirection = shape.curl * restDirection;

        auto& velocity = velocities[index];
        auto stiffness = omega * omega;
        auto damping = 2.f * shape.damping * omega;
        auto wave = std::sin(forces.flutterPhase - (float) index * 0.85f);
        auto wind = forces.wind + forces.flutter * (wave * along);
        auto push = forces.gravity + wind * forces.drag
                    + (rest - points[index]) * stiffness + anchorVelocity * damping;

        velocity = (velocity + push * dt)
                   * (1.f / (1.f + (forces.drag + damping + stiffness * dt) * dt));
        points[index] += velocity * dt;
    }

    for (auto pass = 0; pass < iterations; ++pass)
    {
        for (auto index = std::size_t {1}; index < count; ++index)
        {
            auto& a = points[index - 1];
            auto& b = points[index];
            auto offset = b - a;
            auto size = std::max(length(offset), 1.0e-5f);
            auto correction = offset * ((size - segmentLength) / size);

            if (index == 1)
            {
                b -= correction;
            }
            else
            {
                a += correction * 0.5f;
                b -= correction * 0.5f;
            }
        }

        for (auto index = std::size_t {2}; index < count; ++index)
            points[index] = forces.collide(points[index]);
    }

    for (auto index = std::size_t {1}; index < count; ++index)
    {
        auto carried = before[index] + moved;
        points[index] =
            carried + clampedLength(points[index] - carried, fastest * dt);
    }

    fitted[0] = anchor;
    limitBends(normalizeOr(shape.direction, up), dt);

    for (auto index = std::size_t {1}; index < count; ++index)
    {
        auto velocity = (points[index] - before[index]) * (1.f / dt) - anchorVelocity;
        velocities[index] = clampedLength(velocity, fastest) + anchorVelocity;
    }
}
} // namespace Litho::Anim
