#include "NightScene.h"

#include <litho_Core/Layout.h>
#include <litho_Core/Noise.h>
#include <litho_Core/Terrain.h>

using namespace EACPModels;

namespace
{
int addMaterial(Model& model, const Vec4& colour, float roughness, const Vec3& glow = {})
{
    auto material = Material {};
    material.baseColourFactor = colour;
    material.metallicFactor = 0.f;
    material.roughnessFactor = roughness;
    material.emissiveFactor = glow;
    model.materials.add(material);
    return model.materials.size() - 1;
}

void addObject(Model& model, const Primitive& primitive, const Vec3& place)
{
    auto mesh = Mesh {};
    mesh.bounds = primitive.bounds;
    mesh.primitives.add(primitive);
    model.meshes.add(mesh);

    auto node = Node {};
    node.meshIndex = model.meshes.size() - 1;
    node.local.translation = place;
    model.nodes.add(node);
}

// Both ways round the grid lie at columns 0 to columns, rows 0 to rows.
void addGridIndices(Primitive& primitive, int rows, int columns)
{
    for (auto row = 0; row < rows; ++row)
        for (auto column = 0; column < columns; ++column)
        {
            auto corner = (std::uint32_t) (row * (columns + 1) + column);
            auto below = corner + (std::uint32_t) columns + 1;

            for (auto index:
                 {corner, below, corner + 1, corner + 1, below, below + 1})
                primitive.indices.add(index);
        }
}

float bumpyGround(float x, float z)
{
    auto rough = Litho::fbm2({x * 1.4f, z * 1.4f}, 3) * 0.10f;
    return Litho::groundHeight(x, z) + rough;
}

Primitive makeTerrain(int material)
{
    constexpr auto cells = 700;
    constexpr auto extent = Litho::Layout::terrainRadius;
    constexpr auto step = 0.05f;

    auto terrain = Primitive {.materialIndex = material};

    for (auto row = 0; row <= cells; ++row)
        for (auto column = 0; column <= cells; ++column)
        {
            auto x = extent * (2.f * (float) column / cells - 1.f);
            auto z = extent * (2.f * (float) row / cells - 1.f);
            auto shade = 0.75f + 0.5f * Litho::fbm2({x * 5.f, z * 5.f}, 8);
            auto grass = Litho::grassDensity(x, z);

            auto vertex = Vertex {};
            vertex.position = {x, bumpyGround(x, z), z};
            vertex.normal = normalize(
                Vec3 {bumpyGround(x - step, z) - bumpyGround(x + step, z),
                      2.f * step,
                      bumpyGround(x, z - step) - bumpyGround(x, z + step)});
            vertex.tangent = {1.f, 0.f, 0.f, 1.f};
            vertex.colour = {(0.24f - 0.14f * grass) * shade,
                             (0.21f + 0.02f * grass) * shade,
                             (0.18f - 0.12f * grass) * shade,
                             1.f};
            terrain.vertices.add(vertex);
            terrain.bounds.include(vertex.position);
        }

    addGridIndices(terrain, cells, cells);
    return terrain;
}

Primitive makeStone(float width, float height, int seed, int material)
{
    constexpr auto columns = 96;
    constexpr auto rows = 96;

    auto stone = Primitive {.materialIndex = material};

    auto pointAt = [&](float around, float up)
    {
        auto angle = around * Litho::twoPi;
        auto taper = std::pow(std::max(1.f - std::pow(up, 7.f), 0.f), 0.5f);
        auto radius = 0.5f * width * (1.f - 0.25f * up) * taper;
        auto way = Vec3 {std::cos(angle), up * height, -std::sin(angle)};
        auto rough = 1.f + 0.22f * Litho::fbm3(way * 1.7f, (std::uint32_t) seed);
        return Vec3 {way.x * radius * rough, up * height, way.z * radius * rough};
    };

    for (auto row = 0; row <= rows; ++row)
        for (auto column = 0; column <= columns; ++column)
        {
            auto around = (float) column / columns;
            auto up = 1.f - (float) row / rows;
            auto across = pointAt(around + 0.004f, up) - pointAt(around - 0.004f, up);
            auto rise = pointAt(around, std::min(up + 0.004f, 0.999f))
                        - pointAt(around, up - 0.004f);

            auto vertex = Vertex {};
            vertex.position = pointAt(around, up);
            vertex.normal =
                row == 0 ? Vec3 {0.f, 1.f, 0.f} : normalize(cross(across, rise));
            vertex.tangent = {1.f, 0.f, 0.f, 1.f};
            auto shade = 0.9f + 0.4f * Litho::fbm3(vertex.position * 6.f, 21);
            vertex.colour = {0.24f * shade, 0.235f * shade, 0.23f * shade, 1.f};
            stone.vertices.add(vertex);
            stone.bounds.include(vertex.position);
        }

    addGridIndices(stone, rows, columns);
    return stone;
}
} // namespace

Litho::Preview::Scene makeNightScene()
{
    auto scene = Litho::Preview::Scene {.title = "Lithophone FX"};
    auto& model = scene.model;

    auto ground = addMaterial(model, {1, 1, 1, 1}, 0.9f);
    auto rock = addMaterial(model, {1, 1, 1, 1}, 0.75f);
    addObject(model, makeTerrain(ground), {});

    for (const auto& stone: Litho::stones())
        addObject(model,
                  makeStone(1.1f, stone.height, stone.index, rock),
                  stone.position);

    const auto& heart = Litho::heart();
    addObject(model,
              makeStone(Litho::Layout::heartBaseWidth, heart.height, 9, rock),
              heart.position);

    // As the game's look has it at dawn 0.
    scene.sun = {.elevationDegrees = -18.f, .azimuthDegrees = 90.f};
    scene.atmosphere.towardMoon = {0.55f, 0.42f, 0.6f};
    scene.atmosphere.moonIlluminance = {0.44f, 0.84f, 1.05f};
    scene.atmosphere.nightGlow = {0.004f, 0.0125f, 0.02f};
    scene.atmosphere.starRadiance = 1.6f;
    scene.options.exposure = 1.7f;
    scene.options.environmentIntensity = 1.f;
    scene.options.autoExposure.enabled = false;
    scene.options.bloom.intensity = 0.14f;
    scene.options.bloom.threshold = 1.f;
    return scene;
}
