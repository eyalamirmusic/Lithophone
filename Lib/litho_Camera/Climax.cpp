#include "Climax.h"
#include "Clearance.h"

#include <algorithm>
#include <limits>

namespace Litho::Camera
{
namespace
{
// From 0 to 1 with a steady middle, and no acceleration at either end.
float glide(float t)
{
    constexpr auto ramp = 0.42f;
    constexpr auto topSpeed = 1.f / (1.f - ramp);

    t = saturate(t);

    if (t > 0.5f)
        return 1.f - glide(1.f - t);

    if (t > ramp)
        return topSpeed * (t - 0.5f * ramp);

    auto s = t / ramp;
    return topSpeed * ramp * s * s * s * (1.f - 0.5f * s);
}

// From one yaw to another by about as much as the eye swings, so that what it swings
// round stays in view.
float turnWith(float swing, float from, float to)
{
    return -swing + angleDifference(-swing, to - from);
}

float across(const Vec3& vector)
{
    return std::hypot(vector.x, vector.z);
}

float distanceToSegment(const Vec3& point, const Vec3& from, const Vec3& to)
{
    auto way = Vec3 {to.x - from.x, 0.f, to.z - from.z};
    auto toPoint = Vec3 {point.x - from.x, 0.f, point.z - from.z};
    auto along = saturate(dot(toPoint, way) / std::max(dot(way, way), 1e-4f));
    return length(toPoint - way * along);
}

Vec3 sunriseOver(const Settings& settings)
{
    return settings.heart + settings.east * settings.climax.sunriseDistance;
}
} // namespace

void Climax::reset(const Settings& settings, const Target& target)
{
    time = 0.f;
    place = target.position;
    pip.snap(place);

    chooseReaction(settings);
    chooseReveal(settings, target);
    chooseSunrise(settings, target);
}

void Climax::update(const Settings& settings,
                    const Target& target,
                    const LookInput& look,
                    float dt)
{
    time += dt;

    // On the way to the sunrise only the last view minds where he goes.
    if (time < settings.climax.sunriseFrom)
        place = target.position;

    pip.update(place, 5.f, dt);
    sunrise.update(settings, target, look, dt);
    followSweep(settings);
}

// Pip may still be walking about; the way round never changes for that.
void Climax::followSweep(const Settings& settings)
{
    auto wide = reveal(settings);
    auto last = sunrise.view(settings);
    auto turn = azimuthOf(last.eye - settings.heart)
                - azimuthOf(wide.eye - settings.heart);

    sweep += angleDifference(sweep, turn);
    sweepYaw += angleDifference(sweepYaw, last.yaw - wide.yaw);
}

// Whether something stands between the eye and Pip, or right by the eye.
bool Climax::isHidden(const Settings& settings, const Vec3& eye) const
{
    auto isInTheWay = [&](const Obstacle& obstacle, float room)
    {
        // Pip himself may be standing closer to it than that.
        auto widest = std::min(obstacle.radius + room,
                               0.85f * across(obstacle.base - pip.value));
        return distanceToSegment(obstacle.base, pip.value, eye) < widest
               || across(obstacle.base - eye) < obstacle.radius + 1.f;
    };

    for (const auto& obstacle: settings.obstacles)
        if (isInTheWay(obstacle, 0.4f))
            return true;

    return settings.tree && isInTheWay(*settings.tree, 0.f);
}

// Whether the rising eye would meet something on its way round Pip.
bool Climax::passesObstacle(const Settings& settings, float swing) const
{
    constexpr auto margin = radians(15.f);

    for (const auto& obstacle: settings.obstacles)
    {
        auto toObstacle = obstacle.base - pip.value;

        if (across(toObstacle) > settings.climax.revealDistance)
            continue;

        auto along = angleDifference(reactionAzimuth, azimuthOf(toObstacle))
                     * std::copysign(1.f, swing);

        if (along > 0.f && along < std::abs(swing) + margin)
            return true;
    }

    return false;
}

// In front of Pip, who will be facing the sunrise, with the Heart beside him in the
// background where that can be had.
void Climax::chooseReaction(const Settings& settings)
{
    const auto& s = settings.climax;
    auto front = azimuthOf(sunriseOver(settings) - pip.value);
    auto best = std::numeric_limits<float>::max();

    for (auto step = -18; step <= 18; ++step)
    {
        auto aside = radians(5.f * (float) step);
        auto eye = pip.value + fromAzimuth(front + aside, s.reactionDistance);

        auto toHeart = headingOf(settings.heart - eye);
        auto apart = std::abs(angleDifference(headingOf(pip.value - eye), toHeart));
        auto cost = 0.25f * std::abs(aside)
                    + 2.f * std::max(std::abs(aside) - radians(50.f), 0.f)
                    + std::min(std::abs(apart - s.heartBesidePip), radians(35.f));

        if (isHidden(settings, eye))
            cost += 3.f;

        auto climb = settings.groundHeight(eye.x, eye.z) - pip.value.y;
        cost += std::max(climb - 1.f, 0.f);

        if (cost < best)
        {
            best = cost;
            reactionAzimuth = front + aside;
        }
    }
}

// Beyond Pip as seen from the Heart and to one side of him, the one that is on the
// way to the sunrise.
void Climax::chooseReveal(const Settings& settings, const Target& target)
{
    const auto& s = settings.climax;

    auto out = pip.value - settings.heart;
    out.y = 0.f;

    // Right by the Heart any way is as good as another.
    out += fromAzimuth(reactionAzimuth, 1.f) * std::max(3.f - length(out), 0.f);
    auto outward = azimuthOf(out);
    auto best = std::numeric_limits<float>::max();

    for (auto step = -18; step <= 18; ++step)
    {
        auto lean = radians(5.f * (float) step);
        auto swing = angleDifference(reactionAzimuth, outward + lean);
        auto away = revealDistance(settings, outward + lean);
        auto eye = pip.value + fromAzimuth(outward + lean, away);
        auto cost = 1.5f * std::abs(std::abs(lean) - s.revealLean)
                    + 0.2f * std::abs(swing)
                    + 0.8f * nearestSunrise(settings, target, eye).cost
                    + 0.15f * (s.revealDistance - away);

        if (isHidden(settings, eye))
            cost += 3.f;

        if (passesObstacle(settings, swing))
            cost += 1.5f;

        if (cost < best)
        {
            best = cost;
            revealAzimuth = reactionAzimuth + swing;
        }
    }
}

Climax::Way Climax::nearestSunrise(const Settings& settings,
                                   const Target& target,
                                   const Vec3& from) const
{
    auto best = Way {.cost = std::numeric_limits<float>::max()};

    for (auto side: {-1.f, 1.f})
    {
        auto crane = FinaleCrane {};
        crane.reset(settings, target, side);

        auto eye = crane.view(settings).eye;
        auto turn = angleDifference(azimuthOf(from - settings.heart),
                                    azimuthOf(eye - settings.heart));
        auto toPip = pip.value - eye;
        auto toHeart = settings.heart - eye;
        auto apart =
            std::abs(angleDifference(headingOf(toHeart), headingOf(toPip)));
        auto isBehindHeart = across(toPip) > across(toHeart);

        auto cost = std::abs(turn)
                    + (isBehindHeart && apart < radians(7.f) ? 1.f : 0.f);

        if (cost < best.cost)
            best = {.side = side, .turn = turn, .cost = cost};
    }

    return best;
}

void Climax::chooseSunrise(const Settings& settings, const Target& target)
{
    auto way = nearestSunrise(settings, target, reveal(settings).eye);
    sweep = way.turn;
    sunrise.reset(settings, target, way.side);
    sweepYaw = turnWith(sweep, reveal(settings).yaw, sunrise.view(settings).yaw);
}

// As far as wanted, but not into the cliffs.
float Climax::revealDistance(const Settings& settings, float azimuth) const
{
    const auto& s = settings.climax;

    auto from = pip.value - settings.heart;
    from.y = 0.f;
    auto along = dot(from, fromAzimuth(azimuth, 1.f));
    auto outside = std::min(dot(from, from) - s.widestRadius * s.widestRadius, 0.f);
    auto open = -along + std::sqrt(along * along - outside);
    return std::clamp(open, s.reactionDistance, s.revealDistance);
}

float Climax::closeAzimuth(const Settings& settings) const
{
    return reactionAzimuth + settings.climax.reactionDrift * std::min(time, 9.f);
}

View Climax::reaction(const Settings& settings) const
{
    const auto& s = settings.climax;

    auto away = s.reactionDistance - s.reactionPushIn * std::min(time, 9.f);
    auto eye =
        pip.value + fromAzimuth(closeAzimuth(settings), away, s.reactionHeight);
    eye.y = std::max(eye.y, settings.groundHeight(eye.x, eye.z) + s.leastHeight);

    auto look = pip.value + Vec3 {0.f, s.reactionLookHeight, 0.f} - eye;
    auto toHeart = angleDifference(headingOf(look), headingOf(settings.heart - eye));

    // Makes room for the Heart if it is about where the picture could hold it.
    auto shares = 1.f - smoothstep(radians(34.f), radians(55.f), std::abs(toHeart));

    return {.eye = eye,
            .yaw = headingOf(look) + s.heartShare * toHeart * shares,
            .pitch = elevationOf(look),
            .distance = length(look),
            .fovDegrees = s.reactionFovDegrees};
}

View Climax::reveal(const Settings& settings) const
{
    const auto& s = settings.climax;

    auto away = revealDistance(settings, revealAzimuth);
    auto height = s.revealHeight * lerp(0.35f, 1.f, away / s.revealDistance);
    auto eye = pip.value + fromAzimuth(revealAzimuth, away, height);

    auto toPip = pip.value - eye;
    auto toHeart = settings.heart - eye;
    auto apart = angleDifference(headingOf(toPip), headingOf(toHeart));

    return {.eye = eye,
            .yaw = headingOf(toPip) + 0.55f * apart,
            .pitch = elevationOf(toPip) + s.revealFeet,
            .distance = length(toHeart),
            .fovDegrees = s.revealFovDegrees};
}

View Climax::view(const Settings& settings) const
{
    const auto& s = settings.climax;

    auto close = reaction(settings);
    auto wide = reveal(settings);
    auto last = sunrise.view(settings);

    auto rise = glide((time - s.revealFrom) / s.revealSeconds);
    auto round = glide((time - s.sunriseFrom) / s.sunriseSeconds);

    // The two moves overlap, so the second takes over from the first at speed. The
    // first is about Pip.
    auto swing = revealAzimuth - closeAzimuth(settings);
    auto closeAway = across(close.eye - pip.value);
    auto wideAway = across(wide.eye - pip.value);
    auto eye = pip.value
               + fromAzimuth(closeAzimuth(settings) + swing * rise,
                             lerp(closeAway, wideAway, rise));

    // The second is about the Heart, and brings the whole of the first along.
    auto fromHeart = eye - settings.heart;
    auto toWide = wide.eye - settings.heart;
    auto toLast = last.eye - settings.heart;

    auto azimuth = azimuthOf(fromHeart) + sweep * round;
    auto stretch = lerp(1.f, across(toLast) / std::max(across(toWide), 1.f), round);

    // Deepest late, where the tree may stand.
    auto dip = 1.f - s.sunriseDip * 6.75f * round * round * (1.f - round);
    auto radius = across(fromHeart) * stretch * dip;
    radius = lerp(radius,
                  insideTree(settings, azimuth, radius),
                  smoothstep(0.f, 0.25f, round));

    eye = settings.heart + fromAzimuth(azimuth, radius);
    eye.y = lerp(close.eye.y, wide.eye.y, rise) + (last.eye.y - wide.eye.y) * round;
    eye = liftOver(settings, eye, rise);

    auto mix = [&](float first, float second, float third)
    { return lerp(first, second, rise) + (third - second) * round; };

    return {.eye = eye,
            .yaw = close.yaw + turnWith(swing, close.yaw, wide.yaw) * rise
                   + sweepYaw * round,
            .pitch = mix(close.pitch, wide.pitch, last.pitch),
            .distance = mix(close.distance, wide.distance, last.distance),
            .fovDegrees = mix(close.fovDegrees, wide.fovDegrees, last.fovDegrees)};
}
} // namespace Litho::Camera
