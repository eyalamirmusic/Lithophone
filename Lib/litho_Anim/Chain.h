#pragma once

#include "Motion.h"

#include <functional>
#include <vector>

namespace Litho::Anim
{
struct ChainForces
{
    Vec3 gravity {0.f, -9.8f, 0.f};

    // The air's speed, and how strongly it drags a point along per second.
    Vec3 wind;
    float drag = 3.f;

    // A wave of wind running down the chain.
    Vec3 flutter;
    float flutterPhase = 0.f;

    // Pushes a point out of whatever it is in.
    std::function<Vec3(const Vec3&)> collide = [](const Vec3& point) { return point; };
};

// How a chain holds a shape: every point is sprung to where it would rest.
struct ChainShape
{
    Vec3 direction {0.f, -1.f, 0.f};

    // Along the chain; the spring gets softer toward the tip.
    float rootFrequency = 0.f;
    float tipFrequency = 0.f;
    float damping = 0.3f;

    // Added to the direction's turn from one segment to the next.
    Quat curl;
};

// Points joined by segments of a fixed length, the first one held.
class Chain
{
public:
    Chain(int segmentsToUse, float segmentLengthToUse, float sharpestBendToUse);

    void reset(const Vec3& anchor, const Vec3& direction);
    void update(const Vec3& anchor,
                const ChainShape& shape,
                const ChainForces& forces,
                float dt);

    int segments() const { return (int) points.size() - 1; }
    const Vec3& point(int index) const { return points[(std::size_t) index]; }
    Vec3 direction(int segment) const;

private:
    void limitBends(const Vec3& rootDirection, float dt);

    float segmentLength = 0.07f;
    float sharpestBend = 1.f;
    std::vector<Vec3> points;
    std::vector<Vec3> velocities;
    std::vector<Vec3> before;
    std::vector<Vec3> fitted;
};
} // namespace Litho::Anim
