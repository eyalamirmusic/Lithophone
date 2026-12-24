#include "Backdrop.h"

#include "Layers.h"

#include <litho_Core/Layout.h>
#include <litho_Core/Noise.h>
#include <litho_Core/Terrain.h>

#include <string>

namespace Litho::World
{
namespace
{
constexpr auto sectors = 6;
constexpr auto columnsPerSector = 64;
constexpr auto rows = 36;
constexpr auto innerRadius = Layout::terrainRadius - 0.5f;
constexpr auto outerRadius = 215.f;

struct Ridge
{
    float radius = 0.f;
    float width = 0.f;
    float height = 0.f;

    // The share of it left standing in line with the gap.
    float throughGap = 0.f;
};

constexpr auto ridges = std::array {Ridge {90.f, 17.f, 29.f, 0.04f},
                                    Ridge {136.f, 21.f, 43.f, 0.13f},
                                    Ridge {188.f, 23.f, 58.f, 0.3f}};

float landHeight(float x, float z, std::uint32_t seed)
{
    auto radius = std::sqrt(x * x + z * z);
    auto around = Vec2 {x / radius, z / radius};
    auto away = std::abs(std::atan2(z, x) - Layout::gapAzimuth);
    auto height = -5.f * smoothstep(44.f, 75.f, radius)
                  + 1.5f * noise2({x / 24.f, z / 24.f}, seed);

    for (auto i = std::size_t {0}; i < ridges.size(); ++i)
    {
        const auto& ridge = ridges[i];
        auto own = seed + 17U * (unsigned) i;
        auto crest = ridge.radius + 9.f * noise2(around * 2.1f, own + 1);
        auto off = (radius - crest) / ridge.width;

        // Peaks and saddles, each ridge at its own pace.
        auto scale = 3.f + 1.1f * (float) i;
        auto skyline = 0.74f + 0.42f * noise2(around * scale, own + 2)
                       + 0.24f * (ridged2(around * scale * 2.6f, own + 3) - 0.4f);
        auto open = lerp(ridge.throughGap,
                         1.f,
                         smoothstep(radians(15.f), radians(42.f), away));
        auto body = std::exp(-1.1f * off * off);
        auto spurs = ridged2({x / 21.f, z / 21.f}, own + 4, {.count = 4}) - 0.45f;
        height =
            std::max(height,
                     ridge.height * skyline * open * body
                         + 0.22f * ridge.height * spurs * body * lerp(0.35f, 1.f, open)
                         - 5.f * (1.f - body));
    }

    // Meets the terrain just under its edge.
    auto edge = smoothstep(innerRadius, 62.f, radius);

    if (edge < 1.f)
    {
        auto x0 = around.x * innerRadius;
        auto z0 = around.y * innerRadius;
        height = lerp(groundHeight(x0, z0) - 0.35f, height, edge);
    }

    return height;
}

// The turn runs on past 1 where the azimuth wraps.
Kit::Vertex makeVertex(float azimuth, float turn, float radius, std::uint32_t seed)
{
    constexpr auto reach = 1.2f;
    auto place = fromAzimuth(azimuth, radius);
    auto x = place.x;
    auto z = place.z;

    auto vertex = Kit::Vertex {};
    vertex.position = {x, landHeight(x, z, seed), z};
    vertex.normal = normalize(
        Vec3 {landHeight(x - reach, z, seed) - landHeight(x + reach, z, seed),
              2.f * reach,
              landHeight(x, z - reach, seed) - landHeight(x, z + reach, seed)});

    // The slopes in view face the middle: outward and upward add up on them.
    auto outward = fromAzimuth(azimuth, 1.f);
    constexpr auto repeats = 30.f;
    vertex.uv0 = {repeats * turn,
                  -(radius + 1.1f * vertex.position.y) / TileSize::backdrop};
    vertex.tangent = tangentFor(vertex.normal,
                                {-outward.z, 0.f, outward.x},
                                outward * -0.5f + Vec3 {0.f, -0.85f, 0.f});

    auto patches = noise2({x / 17.f, z / 17.f}, seed + 91);
    auto bare = 1.f - smoothstep(0.62f, 0.84f, vertex.normal.y + 0.12f * patches);
    auto woods = lerp(Vec3 {0.075f, 0.105f, 0.05f},
                      Vec3 {0.17f, 0.18f, 0.085f},
                      0.5f + 0.5f * patches);
    auto colour = lerp(woods, Vec3 {0.3f, 0.275f, 0.25f}, bare);
    vertex.colour = {colour.x, colour.y, colour.z, 1.f};
    return vertex;
}

Kit::Primitive makeSector(int sector, std::uint32_t seed)
{
    auto primitive = Kit::Primitive {};
    constexpr auto side = columnsPerSector + 1;

    for (auto row = 0; row <= rows; ++row)
    {
        auto share = (float) row / rows;
        auto radius = lerp(innerRadius, outerRadius, lerp(share * share, share, 0.6f));

        for (auto column = 0; column < side; ++column)
        {
            constexpr auto columns = sectors * columnsPerSector;
            auto step = sector * columnsPerSector + column;
            auto azimuth = twoPi * (float) (step % columns) / (float) columns;
            auto turn = (float) step / (float) columns;
            primitive.vertices.add(makeVertex(azimuth, turn, radius, seed));
        }
    }

    for (auto row = 0; row < rows; ++row)
        for (auto column = 0; column < columnsPerSector; ++column)
        {
            auto a = (std::uint32_t) (row * side + column);
            auto c = a + side;

            for (auto index: {a, c + 1, c, a, a + 1, c + 1})
                primitive.indices.add(index);
        }

    Kit::updateBounds(primitive);
    return primitive;
}
} // namespace

void addBackdrop(Kit::Model& model, const GroundMaterials& materials, std::uint32_t seed)
{
    auto parts = std::array<Kit::Primitive, sectors> {};
    Kit::parallelRanges(sectors,
                        [&](int begin, int end)
                        {
                            for (auto i = begin; i < end; ++i)
                                parts[(std::size_t) i] = makeSector(i, seed + 5000U);
                        });

    for (auto i = 0; i < sectors; ++i)
        Kit::addObject(model,
                       "backdrop." + std::to_string(i),
                       std::move(parts[(std::size_t) i]),
                       materials.backdrop);
}
} // namespace Litho::World
