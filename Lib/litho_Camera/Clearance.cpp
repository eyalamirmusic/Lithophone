#include "Clearance.h"

#include <algorithm>

namespace Litho::Camera
{
namespace
{
// Room for the shake, which is added afterwards.
constexpr auto spare = 0.05f;

// At least the larger of the two, with the corner rounded over the width.
float smoothMax(float a, float b, float width)
{
    auto overlap = std::max(width - std::abs(a - b), 0.f);
    return std::max(a, b) + overlap * overlap / (4.f * width);
}

struct Column
{
    Column(const Settings& settings, const Obstacle& obstacle)
        : centre {obstacle.base.x, 0.f, obstacle.base.z}
        , radius(obstacle.radius + settings.obstacleClearance + spare)
        , top(obstacle.base.y + obstacle.height + settings.obstacleClearance + spare)
    {
    }

    Vec3 centre;
    float radius;
    float top;
};

float armPastColumn(const FollowSettings& settings,
                    const Column& column,
                    const Vec3& pivot,
                    const Vec3& direction,
                    float fullLength)
{
    auto run = std::max(std::hypot(direction.x, direction.z), 0.01f);
    auto ahead = Vec3 {direction.x / run, 0.f, direction.z / run};
    auto toCentre = Vec3 {column.centre.x - pivot.x, 0.f, column.centre.z - pivot.z};

    auto along = dot(toCentre, ahead);

    if (along <= 0.f)
        return fullLength;

    auto aside = std::abs(cross(toCentre, ahead).y) - column.radius;
    auto heightAt = [&](float distance)
    { return pivot.y + direction.y * distance / run; };
    auto above = std::min(heightAt(along - column.radius),
                          heightAt(along + column.radius))
                 - column.top;

    auto clear = smoothstep(0.f, settings.obstacleFeather, std::max(aside, above));
    auto blocked = (1.f - clear) * smoothstep(0.f, column.radius, along);
    auto before = std::clamp(
        (along - column.radius) / run, settings.shortestArm, fullLength);

    return lerp(fullLength, before, blocked);
}

float armOverGround(const Settings& settings,
                    const Vec3& pivot,
                    const Vec3& direction,
                    float fullLength)
{
    constexpr auto samples = 18;
    const auto& s = settings.follow;
    auto result = fullLength;

    for (auto i = 0; i <= samples; ++i)
    {
        auto reach = lerp(s.shortestArm, fullLength, (float) i / samples);
        auto point = pivot + direction * reach;
        auto clearance = point.y - settings.groundHeight(point.x, point.z)
                         - settings.groundClearance - spare;
        auto clear = smoothstep(0.f, s.groundFeather, clearance);
        result = std::min(result, lerp(reach, fullLength, clear));
    }

    return result;
}

// Slows an eye heading for the column, so that it does not hit it hard.
Vec3 cushion(const Column& column, const Vec3& eye)
{
    constexpr auto depth = 0.5f;

    auto out = Vec3 {eye.x - column.centre.x, 0.f, eye.z - column.centre.z};
    auto away = length(out);

    if (away >= column.radius + depth || away < 0.5f * column.radius
        || eye.y >= column.top)
        return eye;

    auto amount = 1.f - smoothstep(column.top - 0.4f, column.top, eye.y);
    auto push = smoothMax(away, column.radius, depth) - away;
    return eye + out * (amount * push / away);
}

Vec3 pushOut(const Column& column, const Vec3& eye, const Vec3& wanted)
{
    auto out = Vec3 {eye.x - column.centre.x, 0.f, eye.z - column.centre.z};
    auto away = length(out);

    if (away >= column.radius || eye.y >= column.top)
        return eye;

    if (column.top - eye.y < column.radius - away)
        return {eye.x, column.top, eye.z};

    auto normal = away > 0.001f ? out / away : Vec3 {1.f, 0.f, 0.f};
    auto tangent = Vec3 {-normal.z, 0.f, normal.x};

    // Head on and wanting to be on the far side: pick a way round.
    auto across =
        Vec3 {wanted.x - column.centre.x, 0.f, wanted.z - column.centre.z};
    auto farSide = saturate(-dot(across, normal) / column.radius);
    auto way = dot(across, tangent) < 0.f ? -1.f : 1.f;
    auto slide = tangent * (way * farSide * (column.radius - away));

    auto place = column.centre + normalize(normal * column.radius + slide) * column.radius;
    return {place.x, eye.y, place.z};
}
} // namespace

float openArm(const Settings& settings,
              const Vec3& pivot,
              const Vec3& direction,
              float fullLength)
{
    auto result = armOverGround(settings, pivot, direction, fullLength);

    for (const auto& obstacle: settings.obstacles)
        result = std::min(result,
                          armPastColumn(settings.follow,
                                        {settings, obstacle},
                                        pivot,
                                        direction,
                                        fullLength));

    return result;
}

Vec3 liftOver(const Settings& settings, const Vec3& eye, float amount)
{
    auto result = eye;

    if (amount <= 0.f)
        return result;

    for (const auto& obstacle: settings.obstacles)
    {
        auto column = Column {settings, obstacle};
        auto away = std::hypot(eye.x - column.centre.x, eye.z - column.centre.z);
        auto near = 1.f - smoothstep(column.radius + 0.2f, column.radius + 4.f, away);
        auto over = smoothMax(result.y, column.top + 0.4f, 0.8f);
        result.y = lerp(result.y, over, near * amount);
    }

    return result;
}

Vec3 Clearance::update(const Settings& settings, const Vec3& wanted, float dt)
{
    auto lowest = [&](const Vec3& place)
    {
        return settings.groundHeight(place.x, place.z) + settings.groundClearance
               + spare;
    };

    auto aim = wanted;
    aim.y = smoothMax(aim.y, lowest(aim), 0.15f);

    auto eye = aim + correction * std::exp(-6.f * dt);

    for (const auto& obstacle: settings.obstacles)
        eye = cushion({settings, obstacle}, eye);

    for (auto pass = 0; pass < 2; ++pass)
    {
        for (const auto& obstacle: settings.obstacles)
            eye = pushOut({settings, obstacle}, eye, aim);

        eye.y = std::max(eye.y, lowest(eye));
    }

    correction = eye - aim;
    return eye;
}
} // namespace Litho::Camera
