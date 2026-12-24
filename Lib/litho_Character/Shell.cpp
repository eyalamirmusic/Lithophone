#include "Shell.h"

#include <algorithm>
#include <cmath>

namespace Litho::Character
{
using eacp::Maths::halfPi;
using eacp::Maths::pi;

namespace
{
constexpr auto headMiddle = 0.15f;

Profile makeBody()
{
    constexpr auto bottom = -0.098f;
    constexpr auto top = 0.222f;
    constexpr auto widest = -0.006f;
    constexpr auto radius = 0.17f;
    constexpr auto steps = 26;
    auto points = std::vector<Vec2> {};

    for (auto step = 0; step <= steps; ++step)
    {
        auto y = bottom + (top - bottom) * (float) step / (float) steps;
        auto reach = y < widest ? 0.175f : 0.236f;
        auto away = std::abs(y - widest) / reach;
        points.push_back({radius * std::sqrt(1.f - std::pow(away, 2.2f)), y});
    }

    return Profile {std::move(points)};
}

std::vector<Vec2> arcOf(float radius, float from, float to, int steps)
{
    auto points = std::vector<Vec2> {};

    for (auto step = 0; step <= steps; ++step)
    {
        auto angle = from + (to - from) * (float) step / (float) steps;
        points.push_back(
            {radius * std::cos(angle), headMiddle + radius * std::sin(angle)});
    }

    return points;
}

Profile makeHead()
{
    auto points = arcOf(0.17f, degrees(-40.f), degrees(35.f), 16);
    auto chin = std::vector<Vec2> {
        {0.070f, 0.018f}, {0.092f, 0.020f}, {0.110f, 0.026f}, {0.122f, 0.034f}};
    points.insert(points.begin(), chin.begin(), chin.end());
    return Profile {std::move(points)};
}

Profile makeCap()
{
    constexpr auto radius = 0.1765f;
    auto rim = std::asin((capHeight - headMiddle) / radius);
    auto points = arcOf(radius, rim, halfPi, 13);
    points.back().x = 0.f;
    return Profile {std::move(points)};
}

bool nearFront(float turn, float limit)
{
    return std::cos(turn) > std::cos(limit);
}
} // namespace

Profile::Profile(std::vector<Vec2> pointsToUse)
    : points(std::move(pointsToUse))
{
    arcs.push_back(0.f);

    for (auto i = std::size_t {1}; i < points.size(); ++i)
        arcs.push_back(arcs.back()
                       + std::hypot(points[i].x - points[i - 1].x,
                                    points[i].y - points[i - 1].y));
}

float Profile::arcAt(float height) const
{
    for (auto i = std::size_t {1}; i < points.size(); ++i)
    {
        if (points[i].y >= height)
        {
            auto share =
                (height - points[i - 1].y) / (points[i].y - points[i - 1].y);
            return arcs[i - 1] + (arcs[i] - arcs[i - 1]) * std::max(share, 0.f);
        }
    }

    return arcs.back();
}

Vec2 Profile::pointAt(float arc) const
{
    auto found = std::upper_bound(arcs.begin(), arcs.end() - 1, arc);
    auto i = std::max((std::size_t) (found - arcs.begin()), std::size_t {1});
    auto share = std::clamp((arc - arcs[i - 1]) / (arcs[i] - arcs[i - 1]), 0.f, 1.f);
    return points[i - 1] + (points[i] - points[i - 1]) * share;
}

const Profile& bodyProfile()
{
    static const auto profile = makeBody();
    return profile;
}

const Profile& headProfile()
{
    static const auto profile = makeHead();
    return profile;
}

const Profile& capProfile()
{
    static const auto profile = makeCap();
    return profile;
}

Placed onSurface(const Profile& profile, const Vec3& stretch, const Spot& spot)
{
    auto arc = profile.arcAt(spot.height);
    auto point = profile.pointAt(arc);
    auto along = profile.pointAt(arc + 0.004f) - profile.pointAt(arc - 0.004f);
    auto sine = std::sin(spot.turn);
    auto cosine = std::cos(spot.turn);
    auto normal = Vec3 {along.y * sine / stretch.x,
                        -along.x / stretch.y,
                        along.y * cosine / stretch.z};
    return {{point.x * sine * stretch.x,
             point.y * stretch.y,
             point.x * cosine * stretch.z},
            normalize(normal)};
}

const std::vector<Spot>& bodyRivets()
{
    static const auto rivets = []
    {
        auto spots = std::vector<Spot> {};

        for (auto turn = 9.f; turn < 360.f; turn += 18.f)
        {
            if (!nearFront(degrees(turn), degrees(34.f)))
                spots.push_back({degrees(turn), bandHigh + 0.013f});

            spots.push_back({degrees(turn), bandLow - 0.012f});
        }

        for (auto turn: {58.f, 122.f, 238.f, 302.f})
            for (auto height: {0.052f, 0.092f, 0.132f})
                for (auto side: {-1.f, 1.f})
                    spots.push_back({degrees(turn + side * 4.4f), height});

        return spots;
    }();
    return rivets;
}

const std::vector<Spot>& headRivets()
{
    static const auto rivets = []
    {
        auto spots = std::vector<Spot> {};

        for (auto turn = 6.f; turn < 360.f; turn += 12.f)
        {
            if (nearFront(degrees(turn), degrees(76.f)))
                continue;

            spots.push_back({degrees(turn), 0.213f});
            spots.push_back({degrees(turn), 0.062f});
        }

        return spots;
    }();
    return rivets;
}

const std::vector<Spot>& capRivets()
{
    static const auto rivets = []
    {
        auto spots = std::vector<Spot> {};

        for (auto turn = 15.f; turn < 360.f; turn += 30.f)
            spots.push_back({degrees(turn), 0.249f});

        return spots;
    }();
    return rivets;
}

float VisorShape::at(float turn, float height) const
{
    auto x = std::abs(turn) / halfTurn;
    auto y = std::abs(height - centre) / halfHeight;
    return std::pow(std::pow(x, power) + std::pow(y, power), 1.f / power);
}

Spot VisorShape::outline(float angle, float share) const
{
    auto bend = [this](float value)
    { return std::copysign(std::pow(std::abs(value), 2.f / power), value); };

    return {bend(std::cos(angle)) * halfTurn * share,
            centre + bend(std::sin(angle)) * halfHeight * share};
}
} // namespace Litho::Character
