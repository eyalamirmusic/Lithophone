#include "LooseRocks.h"

#include "SingingStone.h"

#include <litho_Core/Noise.h>
#include <litho_Core/Random.h>
#include <litho_Core/Terrain.h>

#include <algorithm>
#include <cmath>

namespace Litho::Stones
{
namespace
{
// The largest extent of each kind, metres.
constexpr auto sizes =
    std::array {0.125f, 0.15f, 0.18f, 0.21f, 0.25f, 0.29f, 0.34f, 0.395f};

struct Kind
{
    int mesh = -1;
    float radius = 0.f;
    std::vector<Vec3> hull;
    std::vector<Vec3> under;
};

Kit::Primitive makeLooseRock(int index, std::uint32_t seed)
{
    auto random = Random(seed, (std::uint64_t) index + 40);
    auto size = sizes[(std::size_t) index];
    auto shape = Vec3 {size, size * random.range(0.6f, 0.8f), size * random.range(0.7f, 0.92f)};
    auto rock = Kit::makeRock({.size = shape,
                               .divisions = 7,
                               .squareness = 0.42f,
                               .lumps = 0.14f,
                               .cuts = 7,
                               .cutDepth = 0.2f,
                               .edgeWear = 0.02f,
                               .creaseDegrees = 42.f,
                               .uvPerMetre = 1.f,
                               .seed = hash(index, 5, seed)});

    // A flat side to lie on, and exactly the size asked for.
    auto floor = -0.34f * shape.y;
    auto widest = rock.bounds.size();
    auto fit = size / std::max({widest.x, widest.y, widest.z});
    Kit::deform(
        rock,
        [=](const Kit::Vertex& vertex)
        {
            auto p = vertex.position;
            p.y = p.y < floor ? floor + 0.06f * (p.y - floor) : p.y;
            return p * fit;
        },
        42.f);
    Kit::bakeOcclusion(rock,
                       {.rays = 32,
                        .distance = 0.2f,
                        .strength = 0.8f,
                        .ground = true,
                        .groundHeight = rock.bounds.minimum.y});
    return rock;
}

// Between the pool and a stone's front, where Pip comes and goes.
bool inApproachLane(const Vec2& place)
{
    for (auto& stone: Litho::stones())
    {
        auto toStone = Vec2 {stone.position.x, stone.position.z};
        auto along = normalize(toStone);
        auto offset = std::abs(place.x * along.y - place.y * along.x);
        auto forward = dot(place, along);

        if (forward > 5.f && forward < length(toStone) + 0.3f && offset < 1.6f)
            return true;
    }

    return false;
}
} // namespace

std::vector<RockDesc> addLooseRocks(Model& model, int material, std::uint32_t seed)
{
    auto rocks = std::array<Kit::Primitive, sizes.size()> {};
    auto kinds = std::array<Kind, sizes.size()> {};

    Kit::parallelRanges(
        (int) sizes.size(),
        [&](int begin, int end)
        {
            for (auto i = begin; i < end; ++i)
                rocks[(std::size_t) i] = makeLooseRock(i, seed);
        });

    for (auto i = std::size_t {0}; i < sizes.size(); ++i)
    {
        auto& rock = rocks[i];
        auto& kind = kinds[i];
        kind.hull = hullAround(rock, 24);

        for (auto& vertex: rock.vertices)
        {
            kind.radius = std::max(kind.radius, length(vertex.position));

            if (vertex.position.y < 0.f)
                kind.under.push_back(vertex.position);
        }

        rock.materialIndex = material;
        kind.mesh =
            Kit::addMesh(model, "looseRock." + std::to_string(i), std::move(rock));
    }

    auto random = Random(seed, 50);
    auto result = std::vector<RockDesc> {};

    auto tryPlace = [&](const Vec2& place, int kindIndex)
    {
        auto& kind = kinds[(std::size_t) kindIndex];

        if (inApproachLane(place) || waterDepth(place.x, place.y) > -0.03f)
            return false;

        for (auto& other: result)
            if (length(Vec2 {other.position.x, other.position.z} - place)
                < other.radius + kind.radius + 0.02f)
                return false;

        auto up = groundNormal(place.x, place.y);
        auto axis = cross(Vec3 {0, 1, 0}, up);
        auto lean = std::asin(std::min(length(axis), 1.f));
        auto level = lean > 1.e-4f ? Quat::fromAxisAngle(normalize(axis), lean)
                                   : Quat::identity();
        auto rotation = level * Quat::fromAxisAngle({0, 1, 0}, random.angle());
        auto y = -10.f;

        for (auto& point: kind.under)
        {
            auto turned = rotation * point;
            y = std::max(y,
                         groundHeight(place.x + turned.x, place.y + turned.z)
                             - turned.y);
        }

        auto name = "rock." + std::to_string(result.size());
        auto position = Vec3 {place.x, y - 0.002f, place.y};
        Kit::addNode(model,
                     name,
                     {.translation = position, .rotation = rotation},
                     -1,
                     kind.mesh);
        result.push_back({.node = name,
                          .position = position,
                          .rotation = rotation,
                          .hullPoints = kind.hull,
                          .radius = kind.radius});
        return true;
    };

    // Many small ones for each large one.
    auto pickKind = [&](int within)
    {
        auto share = random.unit();
        auto kind = std::min((int) (share * share * 8.f), 7);
        return within == 0 ? 7 - random.index(2) : kind;
    };

    for (auto& stone: Litho::stones())
    {
        auto centre = Vec2 {stone.position.x, stone.position.z};
        auto toPool = std::atan2(-centre.y, -centre.x);

        // Fallen in two or three heaps, each about one large piece.
        auto heaps = std::array {toPool + random.range(1.25f, 1.9f),
                                 toPool + random.range(2.6f, 3.6f),
                                 toPool - random.range(1.25f, 1.9f)};

        for (auto i = 0; i < Layout::looseRocksPerStone; ++i)
        {
            for (auto attempt = 0; attempt < 200; ++attempt)
            {
                auto heap = heaps[(std::size_t) (i % 3)];
                auto spread = 0.12f + 0.004f * (float) attempt;
                auto angle = heap + random.spread(spread);
                auto away = Layout::padRadius + random.range(0.25f, 0.6f + spread);
                auto place = centre
                             + Vec2 {std::cos(angle), std::sin(angle)} * away;

                if (tryPlace(place, pickKind(i / 3)))
                    break;
            }
        }
    }

    for (auto i = 0; i < Layout::looseRocksOnShore; ++i)
    {
        for (auto attempt = 0; attempt < 200; ++attempt)
        {
            auto angle = ((float) i + random.spread(0.5f))
                         / (float) Layout::looseRocksOnShore * twoPi;
            auto place = Vec2 {std::cos(angle), std::sin(angle)}
                         * random.range(6.8f, Layout::shoreRadius);

            if (tryPlace(place, pickKind(1)))
                break;
        }
    }

    return result;
}
} // namespace Litho::Stones
