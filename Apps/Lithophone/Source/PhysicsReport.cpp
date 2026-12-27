#include "PhysicsReport.h"

#include <litho_Core/Layout.h>
#include <litho_Core/Random.h>

#include <eacp/Core/Utils/Console.h>
#include <eacp/Core/Utils/Format.h>

#include <algorithm>
#include <cstddef>

namespace Litho
{
namespace
{
using eacp::Console::print;
using eacp::Strings::format;

std::string nameOf(Matter matter)
{
    switch (matter)
    {
        case Matter::Ground:
            return "ground";
        case Matter::Stone:
            return "stone";
        case Matter::Heart:
            return "heart";
        case Matter::ChimeTree:
            return "chime tree";
        case Matter::Rock:
            return "rock";
        case Matter::Chime:
            return "chime";
        case Matter::Pip:
            return "Pip";
        case Matter::Boulder:
            return "boulder";
    }

    return {};
}

void printGroundError(const Physics::World& world)
{
    constexpr auto probes = 20000;

    auto random = Random {5};
    auto worst = 0.f;
    auto total = 0.f;
    auto found = 0;

    for (auto probe = 0; probe < probes; ++probe)
    {
        auto place = random.inDisc(Layout::playableRadius);
        auto from = groundPoint(place.x, place.y) + Vec3 {0.f, 0.5f, 0.f};
        auto hit = world.raycast(from, {0.f, -1.f, 0.f}, 1.f, true);

        if (!hit || PhysicsTag::from(hit->tag).matter != Matter::Ground)
            continue;

        auto error = std::abs(hit->distance - 0.5f);
        worst = std::max(worst, error);
        total += error;
        ++found;
    }

    print(format("physics: ground error {:.4f} m on average, {:.4f} m at worst",
                 total / (float) std::max(found, 1),
                 worst));
}
} // namespace

void PhysicsReport::stepped(double milliseconds)
{
    total += milliseconds;
    worst = std::max(worst, milliseconds);
    ++steps;
}

void PhysicsReport::hit(const Impact& impact)
{
    auto isChime = impact.body == Impact::Body::Chime;
    auto& entry = hits[(isChime ? "chime on " : "rock on ") + nameOf(impact.other)];
    ++entry.count;
    entry.fastest = std::max(entry.fastest, impact.speed);
    entry.hardest = std::max(entry.hardest, impact.impulse);
}

void PhysicsReport::print(const Physics::World& world,
                          const std::vector<Pose>& rocksAtStart,
                          const std::vector<Pose>& rocksNow) const
{
    Litho::print(format("physics: {} steps, {:.4f} ms on average, {:.3f} ms at worst",
                        steps,
                        total / std::max(steps, 1),
                        worst));

    for (const auto& [name, entry]: hits)
        Litho::print(format("physics: {} {} times, up to {:.2f} m/s and {:.1f} N s",
                            name,
                            entry.count,
                            entry.fastest,
                            entry.hardest));

    auto furthest = 0.f;
    auto moved = 0.f;
    auto inPool = 0;

    for (auto index = std::size_t {0}; index < rocksNow.size(); ++index)
    {
        const auto& now = rocksNow[index].position;
        auto away = distance(now, rocksAtStart[index].position);
        furthest = std::max(furthest, away);
        moved += away;
        inPool += waterDepth(now.x, now.z) > 0.f ? 1 : 0;
    }

    Litho::print(format("physics: {} rocks moved {:.2f} m on average, {:.2f} m at "
                        "most; {} lie in the pool",
                        rocksNow.size(),
                        moved / (float) std::max((int) rocksNow.size(), 1),
                        furthest,
                        inPool));
    printGroundError(world);
}
} // namespace Litho
