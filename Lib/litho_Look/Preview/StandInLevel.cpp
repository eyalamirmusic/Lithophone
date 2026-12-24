#include "StandInLevel.h"

#include <litho_Core/Layout.h>
#include <litho_Core/Noise.h>
#include <litho_Core/Terrain.h>

#include <algorithm>

namespace Litho::Look
{
namespace
{
using namespace EACPModels;

Vec4 opaque(const Vec3& colour)
{
    return {colour.x, colour.y, colour.z, 1.f};
}

int addMaterial(Model& model, const Vec3& colour, float roughness)
{
    auto material = Material {};
    material.baseColourFactor = opaque(colour);
    material.metallicFactor = 0.f;
    material.roughnessFactor = roughness;
    model.materials.add(material);
    return model.materials.size() - 1;
}

int addGlow(Model& model, const Vec3& colour, float strength)
{
    auto index = addMaterial(model, colour * 0.2f, 0.4f);
    model.materials[index].emissiveFactor = colour;
    model.materials[index].emissiveStrength = strength;
    return index;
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

void addPointLight(Model& model,
                   const Vec3& place,
                   const Vec3& colour,
                   float intensity,
                   float range)
{
    auto light = Light {};
    light.type = LightType::Point;
    light.colour = colour;
    light.intensity = intensity;
    light.range = range;
    model.lights.add(light);

    auto node = Node {};
    node.lightIndex = model.lights.size() - 1;
    node.local.translation = place;
    model.nodes.add(node);
}

// A sheet of (rows + 1) by (columns + 1) points with normals from their
// neighbours.
template <typename PointAt, typename ColourAt>
Primitive makeSheet(
    int rows, int columns, int material, PointAt&& pointAt, ColourAt&& colourAt)
{
    auto sheet = Primitive {.materialIndex = material};
    auto side = columns + 1;

    for (auto row = 0; row <= rows; ++row)
        for (auto column = 0; column <= columns; ++column)
        {
            auto u = (float) column / (float) columns;
            auto v = (float) row / (float) rows;
            auto du = 0.5f / (float) columns;
            auto dv = 0.5f / (float) rows;
            auto across = pointAt(u + du, v) - pointAt(u - du, v);
            auto along = pointAt(u, v + dv) - pointAt(u, v - dv);

            auto vertex = Vertex {};
            vertex.position = pointAt(u, v);
            vertex.normal = normalize(cross(along, across));
            vertex.tangent = {1.f, 0.f, 0.f, 1.f};
            vertex.colour = opaque(colourAt(vertex.position, vertex.normal));
            sheet.vertices.add(vertex);
            sheet.bounds.include(vertex.position);
        }

    for (auto row = 0; row < rows; ++row)
        for (auto column = 0; column < columns; ++column)
        {
            auto corner = (std::uint32_t) (row * side + column);
            auto next = corner + (std::uint32_t) side;

            for (auto index: {corner, next, corner + 1, corner + 1, next, next + 1})
                sheet.indices.add(index);
        }

    return sheet;
}

Vec3 groundColour(const Vec3& p, const Vec3& normal)
{
    auto patches = 0.5f + 0.5f * fbm2({p.x * 0.9f, p.z * 0.9f}, 7);
    auto speckle = 0.75f + 0.5f * (0.5f + 0.5f * fbm2({p.x * 6.f, p.z * 6.f}, 8));
    auto strata = 0.5f + 0.5f * fbm3({p.x * 0.25f, p.y * 1.4f, p.z * 0.25f}, 9);

    auto rock =
        lerp(Vec3 {0.13f, 0.12f, 0.115f}, Vec3 {0.27f, 0.24f, 0.21f}, strata);
    auto grass =
        lerp(Vec3 {0.055f, 0.095f, 0.030f}, Vec3 {0.13f, 0.15f, 0.05f}, patches);
    auto steep = 1.f - smoothstep(0.72f, 0.88f, normal.y);
    auto growth = grassDensity(p.x, p.z) * (1.f - steep);
    return lerp(rock, grass, growth) * speckle;
}

Vec3 terrainPoint(float x, float z)
{
    auto radius = std::sqrt(x * x + z * z);
    auto craggy = smoothstep(23.f, 28.f, radius);
    auto grassy = grassDensity(x, z);
    auto bumps = fbm2({x * 0.5f, z * 0.5f}, 3, {.count = 5}) * 1.3f * craggy
                 + fbm2({x * 3.f, z * 3.f}, 4) * (0.03f + 0.06f * grassy);
    return {x, groundHeight(x, z) + bumps, z};
}

Primitive makeTerrain(int material)
{
    auto pointAt = [](float u, float v)
    {
        // Denser toward the middle, where the camera is.
        auto spread = [](float t)
        {
            auto s = 2.f * t - 1.f;
            return Layout::terrainRadius * s * (0.55f + 0.45f * s * s);
        };
        return terrainPoint(spread(u), spread(v));
    };
    return makeSheet(640, 640, material, pointAt, groundColour);
}

struct Monolith
{
    // v runs up the side and over the top to its middle.
    Vec3 pointAt(float u, float v) const
    {
        constexpr auto sideShare = 0.85f;
        auto angle = u * twoPi;
        auto up = std::clamp(v / sideShare, -0.1f, 1.f);
        auto inward = std::max((v - sideShare) / (1.f - sideShare), 0.f);
        auto c = std::cos(angle);
        auto s = std::sin(angle);
        auto square = std::pow(c * c * c * c + s * s * s * s, -0.25f);
        auto radius = 0.5f * width * square * (1.f - 0.22f * up * up);
        radius *= 1.f - inward;

        auto rounded = 0.10f * width * inward * (2.f - inward);
        auto p = Vec3 {radius * c * 0.72f, up * height + rounded, radius * s};
        auto chipped = 1.f + 0.10f * fbm3(p * 1.7f, seed, {.count = 5});
        return {p.x * chipped, p.y, p.z * chipped};
    }

    Vec3 toWorld(const Vec3& p) const
    {
        auto c = std::cos(facing);
        auto s = std::sin(facing);
        return {p.x * c - p.z * s, p.y, p.x * s + p.z * c};
    }

    float width = 1.f;
    float height = 3.f;
    float facing = 0.f;
    std::uint32_t seed = 0;
};

Vec3 stoneColour(const Vec3& p, const Vec3&)
{
    auto grain = 0.5f + 0.5f * fbm3(p * 5.f, 21);
    auto stains = 0.5f + 0.5f * fbm3(p * 1.2f, 22);
    return lerp(Vec3 {0.055f, 0.058f, 0.066f}, Vec3 {0.15f, 0.145f, 0.14f}, grain)
           * (0.7f + 0.6f * stains);
}

void addStone(Model& model, const StoneInfo& stone, float width, float facing)
{
    auto shape = Monolith {.width = width,
                           .height = stone.height,
                           .facing = facing,
                           .seed = (std::uint32_t) stone.index + 40};

    auto body = makeSheet(
        90,
        96,
        addMaterial(model, {1.f, 1.f, 1.f}, 0.7f),
        [&](float u, float v) { return shape.toWorld(shape.pointAt(u, v)); },
        stoneColour);
    addObject(model, body, stone.position);

    auto glyph = addGlow(model, stone.glyphColour, 5.f);
    auto strip = makeSheet(
        60,
        8,
        glyph,
        [&](float u, float v)
        {
            auto wave = 0.022f * std::sin(v * 14.f);
            auto point =
                shape.pointAt((u - 0.5f) * 0.022f + wave * 0.5f, 0.2f + 0.45f * v);
            point.x += 0.012f;
            return shape.toWorld(point);
        },
        [](const Vec3&, const Vec3&) { return Vec3 {1.f, 1.f, 1.f}; });
    addObject(model, strip, stone.position);

    auto outward = shape.toWorld({width * 0.36f + 0.45f, 0.f, 0.f});
    addPointLight(model,
                  stone.position + outward + Vec3 {0.f, stone.height * 0.38f, 0.f},
                  stone.glyphColour,
                  0.8f,
                  7.f);
}

void addRock(Model& model, int material, int index)
{
    auto spin = 2.399963f * (float) index;
    auto ring = index % 3 == 0 ? 13.f : 7.4f;
    auto radius = ring + 2.2f * std::sin((float) index * 5.3f);
    auto place = fromAzimuth(spin, std::max(radius, 6.9f));
    auto size = 0.12f + 0.24f * (0.5f + 0.5f * std::sin((float) index * 3.1f));

    auto rock = makeSheet(
        20,
        28,
        material,
        [&](float u, float v)
        {
            auto polar = (v - 0.5f) * pi;
            auto flat = std::cos(polar);
            auto p = Vec3 {flat * std::cos(u * twoPi),
                           std::sin(polar),
                           flat * std::sin(u * twoPi)};
            auto lumps = 1.f + 0.6f * fbm3(p * 1.1f, (std::uint32_t) index + 90);
            return Vec3 {p.x * 1.2f, p.y * 0.7f, p.z} * (size * lumps);
        },
        stoneColour);
    addObject(model, rock, groundPoint(place.x, place.z));
}

void addLantern(Model& model)
{
    constexpr auto warm = Vec3 {1.f, 0.56f, 0.22f};
    auto place = groundPoint(-0.9f, 13.2f);

    auto ball = [](float radius, float stretch)
    {
        return [=](float u, float v)
        {
            auto polar = (v - 0.5f) * pi;
            auto flat = radius * std::cos(polar);
            return Vec3 {flat * std::cos(u * twoPi),
                         radius * stretch * std::sin(polar),
                         flat * std::sin(u * twoPi)};
        };
    };
    auto white = [](const Vec3&, const Vec3&) { return Vec3 {1.f, 1.f, 1.f}; };

    auto glass =
        makeSheet(16, 24, addGlow(model, warm, 4.f), ball(0.085f, 1.2f), white);
    addObject(model, glass, place + Vec3 {0.f, 0.5f, 0.17f});

    auto shell = addMaterial(model, {0.30f, 0.20f, 0.11f}, 0.45f);
    addObject(model,
              makeSheet(24, 32, shell, ball(0.18f, 1.2f), white),
              place + Vec3 {0.f, 0.46f, 0.f});
    addObject(model,
              makeSheet(24, 32, shell, ball(0.17f, 0.9f), white),
              place + Vec3 {0.f, 0.78f, 0.f});

    addPointLight(model, place + Vec3 {0.f, 0.55f, 0.42f}, warm, 1.6f, 8.f);
}
} // namespace

Model makeStandInLevel()
{
    auto model = Model {};
    addObject(model, makeTerrain(addMaterial(model, {1.f, 1.f, 1.f}, 0.92f)), {});

    for (const auto& stone: stones())
        addStone(model, stone, 1.05f, stone.azimuth + pi);

    addStone(model, heart(), Layout::heartBaseWidth * 1.15f, halfPi);

    auto rock = addMaterial(model, {1.4f, 1.35f, 1.25f}, 0.8f);

    for (auto index = 0; index < 34; ++index)
        addRock(model, rock, index);

    addLantern(model);
    return model;
}
} // namespace Litho::Look
