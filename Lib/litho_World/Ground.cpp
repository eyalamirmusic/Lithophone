#include "Ground.h"

#include "Layers.h"

#include <litho_Core/Layout.h>
#include <litho_Core/Noise.h>
#include <litho_Core/Random.h>
#include <litho_Core/Terrain.h>

#include <string>

namespace Litho::World
{
namespace
{
using Kit::parallelRanges;
using Kit::Vertex;

// From the bottom up.
enum Layer
{
    cliffFace,
    cliffSide,
    cliffTop,
    poolBed,
    meadow,
    shore,
    wetShore,
    pad,
    layerCount
};

enum Seed : std::uint32_t
{
    bedSeed = 3001,
    lumpSeed = 3101,
    patchSeed = 3203,
    tintSeed = 3301,
    warpSeed = 3407
};

// The rings round the centre double their vertices on the way out.
constexpr auto fullTurn = 960;
constexpr auto floorRings = 96;
constexpr auto floorSpacing = Layout::meadowRadius / (float) floorRings;
constexpr auto cliffRings = 49;
constexpr auto plateauRings = 6;
constexpr auto cliffEnd = 37.f;
constexpr auto ringCount = floorRings + cliffRings + plateauRings;

// Where the bands of tiles meet.
constexpr auto middleRing = 60;

int segmentsOf(int ring)
{
    auto radius = (float) ring * floorSpacing;
    return radius < 1.5f   ? 60
           : radius < 3.f  ? 120
           : radius < 6.f  ? 240
           : radius < 21.f ? 480
                           : fullTurn;
}

struct Point
{
    Vec3 position;
    Vec3 normal;

    // Turns round the centre, 0 to 1, without the wrap.
    float turn = 0.f;

    // The height the rock's beds are measured at.
    float bedHeight = 0.f;

    // How deep the cliff's own relief sits here, 0 to 1.
    float recess = 0.5f;

    // How far that relief moved the point off the ground's surface.
    Vec3 push;

    std::array<float, layerCount> weights {};
};

float unitNoise(const Vec3& position, float size, std::uint32_t seed)
{
    return noise2(Vec2 {position.x / size, position.z / size}, seed);
}

class GroundBuilder
{
public:
    explicit GroundBuilder(std::uint32_t seedToUse)
        : seed(hash(seedToUse))
    {
        layRings();
        placePoints();
        joinPoints();
        unfold();
        findNormals();
        weighPoints();
    }

    struct Tile
    {
        std::string name;
        std::vector<Corners> triangles;
        int firstLayer = 0;
        int lastLayer = layerCount - 1;
    };

    std::vector<Tile> makeTiles() const
    {
        constexpr auto innerSectors = 6;
        constexpr auto outerSectors = 10;

        auto terrain = std::vector<Tile>(innerSectors + 2 * outerSectors);
        auto cliffs = std::vector<Tile>(outerSectors);
        auto pool = Tile {.name = "poolBed", .firstLayer = poolBed, .lastLayer = poolBed};

        for (auto i = std::size_t {0}; i < triangles.size(); ++i)
        {
            const auto& triangle = triangles[i];
            auto ring = triangle.ring;
            auto sector = [&](int count) { return (int) (triangle.turn * (float) count); };
            auto tile = ring < middleRing ? sector(innerSectors)
                        : ring < floorRings
                            ? innerSectors + sector(outerSectors)
                            : innerSectors + outerSectors + sector(outerSectors);

            terrain[(std::size_t) tile].triangles.push_back(triangle.corners);

            if (ring >= floorRings)
                cliffs[(std::size_t) sector(outerSectors)].triangles.push_back(
                    triangle.corners);

            if ((float) ring * floorSpacing < 9.f)
                pool.triangles.push_back(triangle.corners);
        }

        auto result = std::vector<Tile> {};

        for (auto i = std::size_t {0}; i < terrain.size(); ++i)
        {
            terrain[i].name = "terrain." + std::to_string(i);
            terrain[i].firstLayer = meadow;
            result.push_back(std::move(terrain[i]));
        }

        for (auto i = std::size_t {0}; i < cliffs.size(); ++i)
        {
            cliffs[i].name = "cliff." + std::to_string(i);
            cliffs[i].lastLayer = cliffTop;
            result.push_back(std::move(cliffs[i]));
        }

        result.push_back(std::move(pool));
        return result;
    }

    Kit::Vector<Kit::Primitive> makePrimitives(const Tile& tile,
                                               const GroundMaterials& materials) const
    {
        auto materialOf = std::array {materials.cliff,
                                      materials.cliff,
                                      materials.boulder,
                                      materials.poolBed,
                                      materials.meadow,
                                      materials.shore,
                                      materials.wetShore,
                                      materials.pad};
        auto result = Kit::Vector<Kit::Primitive> {};
        auto first = tile.firstLayer;

        while (first <= tile.lastLayer)
        {
            // Layers of one material go in one draw.
            auto material = materialOf[(std::size_t) first];
            auto last = first;

            while (last < tile.lastLayer
                   && materialOf[(std::size_t) last + 1] == material)
                ++last;

            auto mesh = LayerMesh {(int) points.size(), last - first + 1};

            for (const auto& corners: tile.triangles)
                visibleLayers(
                    corners,
                    layerCount,
                    [&](int point, int layer) { return weightOf(point, layer); },
                    [&](int layer)
                    {
                        if (layer >= first && layer <= last)
                            mesh.add(corners,
                                     layer - first,
                                     [&](int point, int offset)
                                     { return makeVertex(point, first + offset); });
                    });

            if (mesh.primitive.indices.size() > 0)
            {
                mesh.primitive.materialIndex = material;
                Kit::updateBounds(mesh.primitive);
                result.add(std::move(mesh.primitive));
            }

            first = last + 1;
        }

        return result;
    }

private:
    struct Triangle
    {
        Corners corners;
        int ring = 0;
        float turn = 0.f;
    };

    float weightOf(int point, int layer) const
    {
        return points[(std::size_t) point].weights[(std::size_t) layer];
    }

    // One more vertex than segments: the first and last share a place but not
    // their turn.
    void layRings()
    {
        auto next = 1;

        for (auto ring = 1; ring <= ringCount; ++ring)
        {
            starts[(std::size_t) ring] = next;
            next += segmentsOf(ring) + 1;
        }

        points.resize((std::size_t) next);
    }

    // Rings crowd together where the cliff is steep, so its faces get as many
    // vertices as its ledges.
    std::vector<float> findCliffRadii() const
    {
        constexpr auto samples = 130;
        constexpr auto step = (cliffEnd - Layout::meadowRadius) / (float) samples;
        constexpr auto side = (std::size_t) cliffRings + 1;

        auto raw = std::vector<float>(side * fullTurn);

        parallelRanges(
            fullTurn,
            [&](int begin, int end)
            {
                for (auto column = begin; column < end; ++column)
                {
                    auto azimuth = twoPi * (float) column / fullTurn;
                    auto along = std::array<float, samples + 1> {};
                    auto last = 0.f;

                    for (auto i = 0; i <= samples; ++i)
                    {
                        auto place = fromAzimuth(
                            azimuth, Layout::meadowRadius + step * (float) i);
                        auto height = groundHeight(place.x, place.z);

                        if (i > 0)
                        {
                            auto rise = height - last;
                            along[(std::size_t) i] =
                                along[(std::size_t) i - 1] + 0.3f * step
                                + 0.7f * std::sqrt(step * step + rise * rise);
                        }

                        last = height;
                    }

                    auto sample = std::size_t {0};

                    for (auto ring = std::size_t {0}; ring < side; ++ring)
                    {
                        auto wanted = along.back() * (float) ring / cliffRings;

                        while (sample + 2 < along.size() && along[sample + 1] < wanted)
                            ++sample;

                        auto part = (wanted - along[sample])
                                    / (along[sample + 1] - along[sample]);
                        raw[(std::size_t) column * side + ring] =
                            Layout::meadowRadius
                            + step * ((float) sample + saturate(part));
                    }
                }
            },
            16);

        // Neighbours agree, or the triangles between them shear.
        auto smoothed = raw;

        for (auto column = 0; column < fullTurn; ++column)
            for (auto ring = std::size_t {0}; ring < side; ++ring)
            {
                auto sum = 0.f;

                for (auto offset = -3; offset <= 3; ++offset)
                    sum += raw[(std::size_t) ((column + offset + fullTurn) % fullTurn)
                                   * side
                               + ring];

                smoothed[(std::size_t) column * side + ring] = sum / 7.f;
            }

        return smoothed;
    }

    float radiusOf(int ring, int column, const std::vector<float>& cliffRadii) const
    {
        if (ring <= floorRings)
            return (float) ring * floorSpacing;

        if (ring <= floorRings + cliffRings)
            return cliffRadii[(std::size_t) (column % fullTurn) * (cliffRings + 1)
                              + (std::size_t) (ring - floorRings)];

        return lerp(cliffEnd,
                    Layout::terrainRadius,
                    (float) (ring - floorRings - cliffRings) / plateauRings);
    }

    void placePoints()
    {
        auto cliffRadii = findCliffRadii();
        points[0].position = groundPoint(0.f, 0.f);

        parallelRanges(ringCount,
                       [&](int begin, int end)
                       {
                           for (auto ring = begin + 1; ring <= end; ++ring)
                               placeRing(ring, cliffRadii);
                       });
    }

    void placeRing(int ring, const std::vector<float>& cliffRadii)
    {
        auto segments = segmentsOf(ring);

        for (auto i = 0; i <= segments; ++i)
        {
            // The wrap has to land on exactly the same place.
            auto azimuth = twoPi * (float) (i % segments) / (float) segments;
            auto radius = radiusOf(ring, i, cliffRadii);
            auto place = fromAzimuth(azimuth, radius);

            auto& point = points[(std::size_t) (starts[(std::size_t) ring] + i)];
            point.turn = (float) i / (float) segments;
            point.position = groundPoint(place.x, place.z);
            point.bedHeight = point.position.y + tiltAt(point.position);

            if (radius > Layout::meadowRadius + 0.1f && ring < ringCount)
                carve(point, radius);
        }
    }

    // The beds dip and roll round the rim.
    float tiltAt(const Vec3& position) const
    {
        return 1.5f * unitNoise(position, 13.f, seed + bedSeed);
    }

    // 1 where the faces around look one way, less in tight gullies and on noses,
    // where moving every face outward would fold the mesh.
    static float agreementAround(const Vec3& p)
    {
        constexpr auto reach = 0.55f;
        constexpr auto step = 0.12f;
        auto sum = Vec2 {};

        for (auto i = 0; i < 4; ++i)
        {
            auto offset = fromAzimuth(halfPi * (float) i, reach);
            auto x = p.x + offset.x;
            auto z = p.z + offset.z;
            auto fall = Vec2 {groundHeight(x - step, z) - groundHeight(x + step, z),
                              groundHeight(x, z - step) - groundHeight(x, z + step)};
            sum += fall * (1.f / std::max(length(fall), 1.e-5f));
        }

        return 0.25f * length(sum);
    }

    // Beds of different hardness: some stand out, some are eaten back.
    void carve(Point& point, float radius) const
    {
        constexpr auto reach = 0.16f;
        auto& p = point.position;
        auto normal = normalize(Vec3 {groundHeight(p.x - reach, p.z)
                                          - groundHeight(p.x + reach, p.z),
                                      2.f * reach,
                                      groundHeight(p.x, p.z - reach)
                                          - groundHeight(p.x, p.z + reach)});
        auto level = std::sqrt(normal.x * normal.x + normal.z * normal.z);
        auto steep = smoothstep(0.5f, 0.85f, level)
                     * smoothstep(24.2f, 25.4f, radius)
                     * (1.f - smoothstep(cliffEnd, cliffEnd + 2.f, radius));

        if (steep <= 0.f)
            return;

        steep *= smoothstep(0.7f, 0.96f, agreementAround(p));

        constexpr auto thickness = 0.85f;
        auto beds = point.bedHeight / thickness
                    + 0.35f * unitNoise(p, 2.1f, seed + bedSeed + 1);
        auto bed = std::floor(beds);
        auto within = beds - bed;
        auto hardness = [&](float index)
        { return hashUnit((int) index + 500, seed + bedSeed); };
        auto standing = lerp(
            hardness(bed), hardness(bed + 1.f), smoothstep(0.72f, 1.f, within));

        auto lumps = noise3(p * (1.f / 1.5f), seed + lumpSeed);
        auto chips = ridged3(p * (1.f / 0.9f), seed + lumpSeed + 1, {.count = 2});
        auto out = std::clamp(0.8f * (standing - 0.5f) + 0.36f * lumps
                                  + 0.16f * (chips - 0.5f),
                              -0.3f,
                              0.5f);

        point.recess = saturate(0.5f - out * steep);
        point.push = Vec3 {normal.x, 0.f, normal.z} * (out * steep / level);
        p += point.push;
    }

    // Takes the relief back where it turned faces over, which shows as black
    // holes in the gullies.
    void unfold()
    {
        constexpr auto passes = 10;
        constexpr auto kept = 0.6f;
        constexpr auto leastAgreement = 0.3f;

        auto isFolded = std::vector<std::uint8_t> {};

        for (auto pass = 0; pass < passes; ++pass)
        {
            isFolded.assign(points.size(), 0);

            for (const auto& [corners, ring, turn]: triangles)
            {
                if (ring < floorRings)
                    continue;

                const auto& a = points[corners[0]];
                const auto& b = points[corners[1]];
                const auto& c = points[corners[2]];
                auto ab = b.position - a.position;
                auto ac = c.position - a.position;
                auto face = cross(ab, ac);
                auto before = cross(ab - b.push + a.push, ac - c.push + a.push);

                if (dot(face, before) < leastAgreement * length(face) * length(before))
                    for (auto corner: corners)
                        isFolded[corner] = 1;
            }

            // Both ends of a ring are one place.
            for (auto ring = floorRings; ring <= ringCount; ++ring)
            {
                auto first = (std::size_t) starts[(std::size_t) ring];
                auto last = first + (std::size_t) segmentsOf(ring);
                isFolded[first] = isFolded[last] = isFolded[first] | isFolded[last];
            }

            for (auto i = std::size_t {0}; i < points.size(); ++i)
            {
                if (isFolded[i] == 0)
                    continue;

                auto& point = points[i];
                point.position -= point.push * (1.f - kept);
                point.push = point.push * kept;
                point.recess = lerp(0.5f, point.recess, kept);
            }
        }
    }

    void addTriangle(int a, int b, int c, int ring, float turn)
    {
        triangles.push_back(
            {{(std::uint32_t) a, (std::uint32_t) b, (std::uint32_t) c}, ring, turn});
    }

    // Counter-clockwise from above: azimuth turns from +X to +Z, clockwise.
    void joinPoints()
    {
        triangles.reserve(280000);

        for (auto i = 0; i < segmentsOf(1); ++i)
            addTriangle(0, starts[1] + i + 1, starts[1] + i, 0, midTurn(1, i));

        for (auto ring = 1; ring < ringCount; ++ring)
        {
            auto inner = starts[(std::size_t) ring];
            auto outer = starts[(std::size_t) ring + 1];
            auto segments = segmentsOf(ring);
            auto doubled = segmentsOf(ring + 1) != segments;

            for (auto i = 0; i < segments; ++i)
            {
                auto turn = midTurn(ring, i);
                auto a = inner + i;
                auto b = a + 1;

                if (doubled)
                {
                    auto c = outer + 2 * i;
                    addTriangle(a, c + 1, c, ring, turn);
                    addTriangle(a, b, c + 1, ring, turn);
                    addTriangle(b, c + 2, c + 1, ring, turn);
                    continue;
                }

                auto c = outer + i;

                // The shorter diagonal follows the ledges.
                if (heightGap(a, c + 1) < heightGap(b, c))
                {
                    addTriangle(a, c + 1, c, ring, turn);
                    addTriangle(a, b, c + 1, ring, turn);
                }
                else
                {
                    addTriangle(a, b, c, ring, turn);
                    addTriangle(b, c + 1, c, ring, turn);
                }
            }
        }
    }

    float midTurn(int ring, int segment) const
    {
        return ((float) segment + 0.5f) / (float) segmentsOf(ring);
    }

    float heightGap(int a, int b) const
    {
        return distance(points[(std::size_t) a].position,
                        points[(std::size_t) b].position);
    }

    void findNormals()
    {
        for (const auto& [corners, ring, turn]: triangles)
        {
            auto& a = points[corners[0]];
            auto& b = points[corners[1]];
            auto& c = points[corners[2]];
            auto face = cross(b.position - a.position, c.position - a.position);
            a.normal += face;
            b.normal += face;
            c.normal += face;
        }

        for (auto ring = 1; ring <= ringCount; ++ring)
        {
            auto& first = points[(std::size_t) starts[(std::size_t) ring]];
            auto& last = points[(std::size_t) (starts[(std::size_t) ring]
                                               + segmentsOf(ring))];
            first.normal = last.normal = first.normal + last.normal;
        }

        for (auto& point: points)
            point.normal = normalize(point.normal);
    }

    void weighPoints()
    {
        parallelRanges(
            (int) points.size(),
            [&](int begin, int end)
            {
                for (auto i = begin; i < end; ++i)
                    weigh(points[(std::size_t) i]);
            },
            512);
    }

    void weigh(Point& point) const
    {
        auto& w = point.weights;
        auto& p = point.position;
        auto radius = std::sqrt(p.x * p.x + p.z * p.z);

        w[cliffFace] = 1.f;

        if (radius < 11.f)
        {
            auto dry = smoothstep(0.02f, 0.17f, waterDepth(p.x, p.z));
            auto pebbled = pebbleShare(p, radius);
            w[shore] = pebbled * (1.f - dry);

            auto wander = 0.05f * unitNoise(p, 0.9f, seed + patchSeed + 1);
            w[wetShore] =
                w[shore] * (1.f - smoothstep(0.f, 0.09f, p.y + wander));
            w[poolBed] = radius < 7.7f ? 1.f : 0.f;
        }

        if (radius > 7.2f)
            w[meadow] = meadowWeight(point, radius);

        if (radius > 9.f && radius < 22.f)
            w[pad] = std::max(padWeight(p),
                              saturate(1.15f * std::sqrt(pathMask(p.x, p.z))));

        if (radius > Layout::meadowRadius - 0.5f)
        {
            auto outward = Vec3 {p.x / radius, 0.f, p.z / radius};
            auto facing = std::abs(dot(point.normal, outward));
            auto across =
                std::abs(point.normal.x * outward.z - point.normal.z * outward.x);
            w[cliffSide] =
                smoothstep(0.45f, 0.6f, across / std::max(across + facing, 1.e-4f));
            w[cliffTop] = smoothstep(0.7f, 0.86f, point.normal.y);
        }
    }

    // The share of the ground around that is pebbles or water.
    float pebbleShare(const Vec3& p, float radius) const
    {
        if (radius < 6.8f)
            return 1.f;

        constexpr auto directions = 8;
        auto count = 0.f;

        for (auto i = 0; i < directions; ++i)
            for (auto reach: {0.2f, 0.5f, 0.85f})
            {
                auto offset = fromAzimuth(twoPi * ((float) i + reach) / directions, reach);
                auto surface = surfaceAt(p.x + offset.x, p.z + offset.z);
                count += surface == Surface::Pebbles || surface == Surface::Water;
            }

        return count / (3.f * directions);
    }

    float padWeight(const Vec3& p) const
    {
        auto nearest = 100.f;

        for (const auto& stone: stones())
            nearest = std::min(
                nearest,
                length(Vec2 {p.x - stone.position.x, p.z - stone.position.z}));

        auto fray = 0.35f * unitNoise(p, 0.8f, seed + patchSeed + 2);
        return 1.f - smoothstep(2.2f, 3.7f, nearest + fray);
    }

    // Grass keeps to the level parts of the rim and leaves some of them bare.
    float meadowWeight(const Point& point, float radius) const
    {
        if (radius < Layout::meadowRadius)
            return 1.f;

        const auto& p = point.position;
        auto patches = 0.6f * unitNoise(p, 2.6f, seed + patchSeed)
                       + 0.4f * unitNoise(p, 0.8f, seed + patchSeed + 3);
        auto level = smoothstep(0.74f, 0.93f, point.normal.y + 0.1f * patches);
        auto onRock =
            smoothstep(2.4f, 4.5f, p.y) * (0.35f - 0.75f * patches);
        auto grown = saturate(level * (1.f - saturate(onRock)));
        return std::max(grown, 1.f - smoothstep(24.f, 24.9f, radius));
    }

    Vertex makeVertex(int index, int layer) const
    {
        const auto& point = points[(std::size_t) index];
        const auto& p = point.position;

        auto vertex = Vertex {};
        vertex.position = p + point.normal * liftOf(layer);
        vertex.normal = point.normal;

        auto colour = tintOf(point, layer);
        auto weight = point.weights[(std::size_t) layer];
        vertex.colour = {colour.x, colour.y, colour.z, coverageAlpha(weight)};

        if (layer <= cliffSide)
            projectWall(vertex, point, layer);
        else
            projectFloor(vertex, p, layer);

        return vertex;
    }

    // Just enough for the depth buffer; the ground that hides nothing stays put.
    static float liftOf(int layer)
    {
        constexpr auto lifts =
            std::array {-0.036f, -0.024f, -0.012f, 0.f, 0.f, 0.004f, 0.008f, 0.005f};
        return lifts[(std::size_t) layer];
    }

    // The beds run along u whichever way the rock faces.
    void projectWall(Vertex& vertex, const Point& point, int layer) const
    {
        const auto& p = point.position;
        auto radius = std::sqrt(p.x * p.x + p.z * p.z);
        auto outward = Vec3 {p.x / radius, 0.f, p.z / radius};
        auto across = Vec3 {-outward.z, 0.f, outward.x};

        if (layer == cliffFace)
        {
            constexpr auto repeats = 47.f;
            vertex.uv0.x = repeats * point.turn;
        }
        else
        {
            vertex.uv0.x = radius / TileSize::cliff + 0.37f;
            across = outward;
        }

        vertex.uv0.y = -point.bedHeight / TileSize::cliff;
        vertex.tangent = tangentFor(vertex.normal, across, {0.f, -1.f, 0.f});
    }

    // Turned and pushed about slowly, so the tiles never line up in rows.
    void projectFloor(Vertex& vertex, const Vec3& p, int layer) const
    {
        constexpr auto tiles = std::array {TileSize::cliff,
                                           TileSize::cliff,
                                           1.7f * TileSize::boulder,
                                           TileSize::poolBed,
                                           TileSize::meadow,
                                           TileSize::shore,
                                           TileSize::shore,
                                           TileSize::pad};

        auto angle = 0.47f + (layer == wetShore ? shore : layer) * 1.1f;
        auto right = Vec3 {std::cos(angle), 0.f, std::sin(angle)};
        auto down = Vec3 {-right.z, 0.f, right.x};
        auto pushX = 0.75f * unitNoise(p, 5.3f, seed + warpSeed);
        auto pushY = 0.75f * unitNoise(p, 5.3f, seed + warpSeed + 1);
        auto scale = 1.f / tiles[(std::size_t) layer];

        vertex.uv0 = {(dot(p, right) + pushX) * scale, (dot(p, down) + pushY) * scale};
        vertex.tangent = tangentFor(vertex.normal, right, down);
    }

    Vec3 tintOf(const Point& point, int layer) const
    {
        const auto& p = point.position;
        auto broad = unitNoise(p, 9.f, seed + tintSeed);
        auto middling = unitNoise(p, 2.7f, seed + tintSeed + 1);
        auto light = 1.f + 0.3f * broad + 0.22f * middling;

        if (layer <= cliffTop)
            return rockTint(point, light);

        if (layer == poolBed)
        {
            auto depth = saturate(waterDepth(p.x, p.z) / Layout::poolDepth);
            return lerp(Vec3 {1.f, 0.97f, 0.9f}, Vec3 {0.32f, 0.42f, 0.42f}, depth)
                   * light;
        }

        if (layer == shore || layer == wetShore)
        {
            auto wander = 0.05f * unitNoise(p, 0.9f, seed + patchSeed + 1);
            auto dry = smoothstep(0.02f, 0.2f, p.y + wander);
            return lerp(Vec3 {0.5f, 0.45f, 0.38f}, Vec3 {1.f, 0.98f, 0.94f}, dry)
                   * light;
        }

        if (layer == pad)
            return Vec3 {1.f, 0.96f, 0.9f} * light;

        auto thick = grassDensity(p.x, p.z);
        auto dryness = smoothstep(
            -0.35f, 0.45f, unitNoise(p, 6.f, seed + tintSeed + 2) + 0.4f * middling);
        auto lush = Vec3 {0.82f, 1.02f, 0.66f};
        auto parched = Vec3 {1.14f, 1.06f, 0.84f};
        return lerp(lush, parched, dryness) * light * lerp(1.08f, 0.8f, thick);
    }

    Vec3 rockTint(const Point& point, float light) const
    {
        const auto& p = point.position;
        auto level = point.bedHeight / 1.9f + 0.3f * unitNoise(p, 3.f, seed + tintSeed + 3);
        auto bed = std::floor(level);
        auto blend = smoothstep(0.75f, 1.f, level - bed);
        auto tone = [&](float index)
        {
            auto shade = 0.48f + 0.5f * hashUnit((int) index + 90, seed + tintSeed);
            auto warmth = hashUnit((int) index + 90, seed + tintSeed + 1);
            return lerp(Vec3 {0.93f, 0.97f, 1.04f}, Vec3 {1.12f, 1.f, 0.84f}, warmth)
                   * shade;
        };
        auto colour = lerp(tone(bed), tone(bed + 1.f), blend);

        // Eaten-back beds see less sky; the foot stays damp and grows green.
        colour = colour * lerp(1.2f, 0.5f, smoothstep(0.3f, 0.95f, point.recess));
        auto foot = 1.f - smoothstep(2.f, 5.f, p.y);
        colour = colour * lerp(Vec3 {1.f, 1.f, 1.f}, Vec3 {0.66f, 0.72f, 0.56f}, foot);
        auto growth = smoothstep(0.35f, 0.8f, point.normal.y);
        return colour * lerp(Vec3 {1.f, 1.f, 1.f}, Vec3 {0.86f, 0.95f, 0.68f}, growth)
               * light;
    }

    std::uint32_t seed = 0;
    std::array<int, (std::size_t) ringCount + 1> starts {};
    std::vector<Point> points;
    std::vector<Triangle> triangles;
};
} // namespace

void addGround(Kit::Model& model, const GroundMaterials& materials, std::uint32_t seed)
{
    auto builder = GroundBuilder {seed};
    auto tiles = builder.makeTiles();
    auto primitives = std::vector<Kit::Vector<Kit::Primitive>>(tiles.size());

    parallelRanges((int) tiles.size(),
                   [&](int begin, int end)
                   {
                       for (auto i = (std::size_t) begin; i < (std::size_t) end; ++i)
                           primitives[i] = builder.makePrimitives(tiles[i], materials);
                   });

    for (auto i = std::size_t {0}; i < tiles.size(); ++i)
    {
        auto mesh = Kit::addMesh(model, tiles[i].name, std::move(primitives[i]));
        Kit::addNode(model, tiles[i].name, {}, -1, mesh);
    }
}
} // namespace Litho::World
