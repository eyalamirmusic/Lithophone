#include "Rocks.h"

#include "Layers.h"

#include <litho_Core/Layout.h>
#include <litho_Core/Noise.h>
#include <litho_Core/Random.h>
#include <litho_Core/Terrain.h>

namespace Litho::World
{
namespace
{
constexpr auto cliffBoulders = 17;
constexpr auto meadowBoulders = 8;

struct Spot
{
    Vec3 position;

    // Across the widest side.
    float size = 1.f;
    bool atCliff = false;
};

float flatDistance(const Vec3& a, const Vec3& b)
{
    return length(Vec2 {a.x - b.x, a.z - b.z});
}

float azimuthFromGap(const Vec3& position)
{
    return std::abs(angleDifference(Layout::gapAzimuth, azimuthOf(position)));
}

bool clearOfPlay(const Vec3& position, float reach)
{
    for (const auto& stone: stones())
        if (flatDistance(position, stone.position) < reach + 3.3f)
            return false;

    if (flatDistance(position, Layout::chimeTreePosition()) < reach + 2.6f
        || flatDistance(position, Layout::playerStart()) < reach + 4.f)
        return false;

    // The opening view, and the way the sun comes in.
    if (std::abs(position.x) < reach + 2.5f && position.z > 0.f)
        return false;

    if (std::abs(position.z) < reach + 2.5f && position.x > 0.f)
        return false;

    for (auto i = 0; i < 8; ++i)
    {
        auto edge = position + fromAzimuth(twoPi * (float) i / 8.f, reach + 0.25f);

        if (pathMask(edge.x, edge.z) > 0.02f)
            return false;
    }

    return pathMask(position.x, position.z) < 0.02f;
}

std::vector<Spot> chooseSpots(Random& random)
{
    auto spots = std::vector<Spot> {};

    auto tryToAdd = [&](const Spot& spot)
    {
        if (!clearOfPlay(spot.position, 0.75f * spot.size))
            return false;

        for (const auto& other: spots)
            if (flatDistance(spot.position, other.position)
                < 0.42f * (spot.size + other.size))
                return false;

        spots.push_back(spot);
        return true;
    };

    // Fallen rocks lie together: a small one often leans on a large one.
    auto scatter = [&](int count, bool atCliff)
    {
        auto wanted = (int) spots.size() + count;

        for (auto attempt = 0; attempt < 4000 && (int) spots.size() < wanted; ++attempt)
        {
            auto spot = Spot {.atCliff = atCliff};
            auto radius =
                atCliff ? random.range(23.3f, 25.f) : random.range(11.f, 22.f);
            auto place = fromAzimuth(random.angle(), radius);

            if (atCliff && azimuthFromGap(place) < radians(25.f))
                continue;

            auto t = random.unit();
            spot.size = atCliff ? lerp(0.9f, 2.f, t * t) : lerp(0.65f, 1.5f, t * t);
            spot.position = groundPoint(place.x, place.z);

            if (!tryToAdd(spot) || (int) spots.size() >= wanted || !random.chance(0.6f))
                continue;

            auto friendly = Spot {.size = spot.size * random.range(0.4f, 0.6f),
                                  .atCliff = atCliff};
            auto beside =
                place
                + fromAzimuth(random.angle(), 0.52f * (spot.size + friendly.size));

            if (length(Vec2 {beside.x, beside.z}) < 25.2f && friendly.size > 0.4f)
            {
                friendly.position = groundPoint(beside.x, beside.z);
                tryToAdd(friendly);
            }
        }
    };

    scatter(cliffBoulders, true);
    scatter(meadowBoulders, false);
    return spots;
}

// The rock texture projected along the three axes, overlapping where a face
// lies between two of them.
Kit::Primitive dressRock(const Kit::Primitive& rock, float uvPerMetre)
{
    enum Side
    {
        alongX,
        alongZ,
        alongY,
        sides
    };

    auto weight = [&](int index, int side)
    {
        const auto& normal = rock.vertices[index].normal;
        auto x = std::abs(normal.x);
        auto z = std::abs(normal.z);

        if (side == alongX)
            return 1.f;

        if (side == alongZ)
            return smoothstep(0.42f, 0.58f, z / std::max(x + z, 1.e-4f));

        return smoothstep(0.55f, 0.75f, std::abs(normal.y));
    };

    auto makeVertex = [&](int index, int side)
    {
        auto vertex = rock.vertices[index];
        auto p = vertex.position * uvPerMetre;
        auto across = Vec3 {};
        auto down = Vec3 {0.f, -1.f, 0.f};

        if (side == alongX)
        {
            across = {0.f, 0.f, 1.f};
            vertex.uv0 = {p.z, -p.y};
        }
        else if (side == alongZ)
        {
            across = {1.f, 0.f, 0.f};
            vertex.uv0 = {p.x + 0.37f, -p.y + 0.21f};
        }
        else
        {
            across = {1.f, 0.f, 0.f};
            down = {0.f, 0.f, 1.f};
            vertex.uv0 = {p.x + 0.71f, p.z + 0.53f};
        }

        vertex.position += vertex.normal * (0.004f * (float) (side - alongY));
        vertex.tangent = tangentFor(vertex.normal, across, down);
        vertex.colour.w = coverageAlpha(weight(index, side));
        return vertex;
    };

    auto mesh = LayerMesh {(int) rock.vertices.size(), sides};

    for (auto i = 0; i < rock.indices.size(); i += 3)
    {
        auto corners =
            Corners {rock.indices[i], rock.indices[i + 1], rock.indices[i + 2]};
        visibleLayers(corners,
                      sides,
                      weight,
                      [&](int side) { mesh.add(corners, side, makeVertex); });
    }

    Kit::updateBounds(mesh.primitive);
    return std::move(mesh.primitive);
}

Kit::Primitive makeBoulder(const Vec3& size, std::uint32_t seed, float buriedBelow)
{
    auto rock = Kit::makeRock({.size = size,
                               .divisions = size.x > 1.3f ? 14 : 10,
                               .squareness = 0.4f,
                               .lumps = 0.17f,
                               .lumpFrequency = 1.5f,
                               .grain = 0.014f,
                               .grainFrequency = 5.f,
                               .cuts = 9,
                               .cutDepth = 0.19f,
                               .edgeWear = 0.03f,
                               .seed = seed});
    auto offset = (float) (seed % 977U);

    Kit::multiplyColour(
        rock,
        [&](const Kit::Vertex& vertex)
        {
            auto& p = vertex.position;
            auto shade = 1.f + 0.3f * noise3(p * 1.6f + Vec3 {offset, 0.f, 0.f}, seed);
            auto contact = smoothstep(-0.05f, 0.32f, p.y - buriedBelow);
            auto green = smoothstep(0.35f, 0.9f, vertex.normal.y)
                         * smoothstep(-0.25f, 0.3f,
                                      noise3(p * 2.3f + Vec3 {0.f, offset, 0.f}, seed));
            auto colour = lerp(Vec3 {0.4f, 0.42f, 0.32f}, Vec3 {1.f, 0.97f, 0.92f}, contact)
                          * shade;
            colour = lerp(colour, colour * Vec3 {0.72f, 0.88f, 0.45f}, green);
            return Vec4 {colour.x, colour.y, colour.z, 1.f};
        });

    return rock;
}

int addStoneMesh(Kit::Model& model,
                 const std::string& name,
                 int material,
                 const Kit::Rock& shape,
                 float uvPerMetre,
                 const Vec3& tint)
{
    auto stone = Kit::makeRock(shape);
    Kit::projectBox(stone, uvPerMetre);
    Kit::setColour(stone, {tint.x, tint.y, tint.z, coverageAlpha(1.f)});
    stone.materialIndex = material;
    return Kit::addMesh(model, name, std::move(stone));
}

Quat tumbled(Random& random)
{
    return Quat::fromAxisAngle(random.onSphere(), random.angle());
}
} // namespace

std::vector<Boulder> addBoulders(Kit::Model& model,
                                 const GroundMaterials& materials,
                                 std::uint32_t seed)
{
    auto random = Random {seed, 41};
    auto spots = chooseSpots(random);
    auto result = std::vector<Boulder>(spots.size());
    auto meshes = std::vector<Kit::Primitive>(spots.size());
    auto sizes = std::vector<Vec3> {};

    for (auto i = std::size_t {0}; i < spots.size(); ++i)
    {
        const auto& spot = spots[i];
        auto size = spot.size
                    * Vec3 {1.f, random.range(0.62f, 0.92f), random.range(0.7f, 0.95f)};
        sizes.push_back(size);

        auto lean = Quat::fromAxisAngle(
            fromAzimuth(random.angle(), 1.f), random.range(0.f, radians(12.f)));
        auto turn = Quat::fromAxisAngle({0.f, 1.f, 0.f}, random.angle());

        auto& boulder = result[i];
        boulder.node = "boulder." + std::to_string(i);
        boulder.rotation = lean * turn;
        boulder.position =
            spot.position + Vec3 {0.f, size.y * random.range(0.04f, 0.16f), 0.f};
    }

    Kit::parallelRanges(
        (int) spots.size(),
        [&](int begin, int end)
        {
            for (auto i = (std::size_t) begin; i < (std::size_t) end; ++i)
            {
                auto& boulder = result[i];
                auto buried = spots[i].position.y - boulder.position.y;
                auto rock = makeBoulder(sizes[i], seed * 131U + (unsigned) i, buried);

                for (const auto& point: Kit::hullPoints(rock, 28))
                {
                    boulder.hullPoints.push_back(point);
                    boulder.radius = std::max(boulder.radius, length(point));
                }

                meshes[i] = dressRock(rock, 1.f / TileSize::boulder);
            }
        });

    for (auto i = std::size_t {0}; i < spots.size(); ++i)
        Kit::addObject(model,
                       result[i].node,
                       std::move(meshes[i]),
                       materials.boulder,
                       TRS {.translation = result[i].position,
                            .rotation = result[i].rotation});

    return result;
}

void addLooseStones(Kit::Model& model,
                    const GroundMaterials& materials,
                    std::uint32_t seed)
{
    auto random = Random {seed, 43};

    auto addKind = [&](const std::string& name, int mesh, auto&& place, int count)
    {
        auto node = Kit::addNode(model, name, {}, -1, mesh);

        for (auto attempt = 0;
             attempt < count * 40 && model.nodes[node].instances.size() < count;
             ++attempt)
        {
            auto stone = TRS {};

            if (place(stone))
                model.nodes[node].instances.add(stone);
        }
    };

    auto placeScree = [&](TRS& stone)
    {
        auto spread = random.unit();
        auto place = fromAzimuth(random.angle(), 23.4f + 3.6f * spread);

        // In fans, below the gullies.
        auto gathered = noise2({place.x / 3.1f, place.z / 3.1f}, seed + 5);

        if (gathered < random.range(-0.25f, 0.35f)
            || azimuthFromGap(place) < radians(17.f)
            || slopeDegrees(place.x, place.z) > 44.f
            || !clearOfPlay(place, 0.f))
            return false;

        auto t = random.unit();
        auto size = lerp(0.06f, 0.42f, t * t * t);
        stone.translation = groundPoint(place.x, place.z)
                            + Vec3 {0.f, size * random.range(0.f, 0.22f), 0.f};
        stone.rotation = tumbled(random);
        stone.scale = Vec3 {1.f, 1.f, 1.f} * size;
        return true;
    };

    auto placePebble = [&](TRS& stone)
    {
        auto place = fromAzimuth(random.angle(), random.range(5.8f, 10.f));
        auto gathered = noise2({place.x / 1.4f, place.z / 1.4f}, seed + 6);
        auto surface = surfaceAt(place.x, place.z);
        auto inGrass = surface == Surface::Grass;

        if (gathered < random.range(-0.3f, 0.3f) || waterDepth(place.x, place.z) > 0.2f
            || (inGrass && !random.chance(0.12f)))
            return false;

        auto t = random.unit();
        auto size = lerp(0.035f, 0.17f, t * t * t);
        stone.translation = groundPoint(place.x, place.z)
                            + Vec3 {0.f, size * random.range(0.02f, 0.14f), 0.f};
        stone.rotation =
            Quat::fromAxisAngle({0.f, 1.f, 0.f}, random.angle())
            * Quat::fromAxisAngle({1.f, 0.f, 0.f}, random.spread(0.25f));
        stone.scale = Vec3 {1.f, 1.f, 1.f} * size;
        return true;
    };

    constexpr auto kinds = 3;
    auto screeTints = std::array {Vec3 {0.95f, 0.9f, 0.82f},
                                  Vec3 {0.72f, 0.72f, 0.72f},
                                  Vec3 {1.15f, 1.02f, 0.84f}};
    auto pebbleTints = std::array {Vec3 {1.25f, 1.2f, 1.12f},
                                   Vec3 {0.7f, 0.72f, 0.76f},
                                   Vec3 {1.2f, 0.98f, 0.78f}};

    for (auto i = 0; i < kinds; ++i)
    {
        auto name = "scree." + std::to_string(i);
        auto mesh = addStoneMesh(model,
                                 name,
                                 materials.boulder,
                                 {.size = {1.f, 0.66f, 0.82f},
                                  .divisions = 3,
                                  .squareness = 0.4f,
                                  .lumps = 0.2f,
                                  .cuts = 8,
                                  .cutDepth = 0.22f,
                                  .edgeWear = 0.02f,
                                  .creaseDegrees = 38.f,
                                  .seed = seed + 700 + (unsigned) i},
                                 0.5f,
                                 screeTints[(std::size_t) i]);
        addKind(name, mesh, placeScree, 75);
    }

    for (auto i = 0; i < kinds; ++i)
    {
        auto name = "pebbles." + std::to_string(i);
        auto mesh = addStoneMesh(model,
                                 name,
                                 materials.boulder,
                                 {.size = {1.f, 0.5f, 0.78f},
                                  .divisions = 3,
                                  .squareness = 0.1f,
                                  .lumps = 0.09f,
                                  .grain = 0.f,
                                  .seed = seed + 800 + (unsigned) i},
                                 0.16f,
                                 pebbleTints[(std::size_t) i]);
        addKind(name, mesh, placePebble, 90);
    }
}
} // namespace Litho::World
