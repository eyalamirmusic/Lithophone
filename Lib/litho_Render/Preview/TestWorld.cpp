#include "TestWorld.h"

#include <EACPModels/Procedural/Quads.h>

#include <cmath>
#include <cstdint>
#include <numbers>
#include <string>

namespace Litho::Render::Demo
{
using namespace EACPModels;

namespace
{
constexpr auto groundReach = 14.f;
constexpr auto groundCells = 140;
constexpr auto reedCount = 260;

// A box around `centre`, its faces' uvs running over a unit each.
void appendBox(Primitive& primitive, const Vec3& centre, const Vec3& size)
{
    auto x = Vec3 {size.x, 0.f, 0.f};
    auto y = Vec3 {0.f, size.y, 0.f};
    auto z = Vec3 {0.f, 0.f, size.z};
    auto low = centre - size * 0.5f;
    appendParallelogram(primitive, low + z, x, y);
    appendParallelogram(primitive, low + x, -x, y);
    appendParallelogram(primitive, low + x + z, -z, y);
    appendParallelogram(primitive, low, z, y);
    appendParallelogram(primitive, low + y + z, x, -z);
    appendParallelogram(primitive, low, x, z);
}

int addMesh(Model& model, Primitive primitive, const std::string& name)
{
    auto mesh = Mesh {};
    mesh.name = name;
    mesh.bounds = primitive.bounds;
    mesh.primitives.add(std::move(primitive));
    model.meshes.add(std::move(mesh));
    return model.meshes.size() - 1;
}

int addNode(Model& model,
            const std::string& name,
            int mesh,
            const Vec3& offset,
            int parent = -1)
{
    auto node = Node {};
    node.name = name;
    node.meshIndex = mesh;
    node.local.translation = offset;
    node.parent = parent;
    model.nodes.add(std::move(node));
    return model.nodes.size() - 1;
}

// Two tones in `tiles` checks a side, with a grain so that mips show.
int addCheckTexture(Model& model, const Vec3& light, const Vec3& dark, int tiles)
{
    constexpr auto side = 256;
    auto image = ImageData {};
    image.width = side;
    image.height = side;
    image.rgba.reserve(side * side * 4);

    for (int y = 0; y < side; ++y)
    {
        for (int x = 0; x < side; ++x)
        {
            auto even = (x * tiles / side + y * tiles / side) % 2 == 0;
            auto grain = 0.85f + 0.15f * static_cast<float>((x * 7 + y * 13) % 8) / 7.f;
            auto tone = (even ? light : dark) * grain;

            for (auto channel: {tone.x, tone.y, tone.z, 1.f})
                image.rgba.add(static_cast<std::uint8_t>(channel * 255.f));
        }
    }

    model.images.add(std::move(image));
    model.samplers.add(Sampler {});
    model.textures.add(TextureRef {model.images.size() - 1,
                                   model.samplers.size() - 1});
    return model.textures.size() - 1;
}

Material makeMaterial(const std::string& name, const Vec3& colour, float roughness)
{
    auto material = Material {};
    material.name = name;
    material.baseColourFactor = {colour.x, colour.y, colour.z, 1.f};
    material.metallicFactor = 0.f;
    material.roughnessFactor = roughness;
    return material;
}

Primitive makeBowl()
{
    auto bowl = Primitive {};
    bowl.materialIndex = 0;
    constexpr auto cell = 2.f * groundReach / static_cast<float>(groundCells);
    constexpr auto side = groundCells + 1;

    for (int row = 0; row < side; ++row)
    {
        for (int column = 0; column < side; ++column)
        {
            auto x = static_cast<float>(column) * cell - groundReach;
            auto z = static_cast<float>(row) * cell - groundReach;
            auto vertex = Vertex {};
            vertex.position = {x, groundHeight(x, z), z};
            vertex.normal = normalize(
                Vec3 {groundHeight(x - cell, z) - groundHeight(x + cell, z),
                      2.f * cell,
                      groundHeight(x, z - cell) - groundHeight(x, z + cell)});
            vertex.tangent = {1.f, 0.f, 0.f, 1.f};
            vertex.uv0 = {x * 0.25f, z * 0.25f};
            bowl.vertices.add(vertex);
            bowl.bounds.include(vertex.position);
        }
    }

    for (int row = 0; row < groundCells; ++row)
    {
        for (int column = 0; column < groundCells; ++column)
        {
            auto corner = static_cast<std::uint32_t>(row * side + column);
            auto below = corner + side;

            for (auto index:
                 {corner, below, corner + 1, corner + 1, below, below + 1})
                bowl.indices.add(index);
        }
    }

    return bowl;
}

// Blades on the bank whose uv1 sways them more toward the tip.
Primitive makeReeds()
{
    auto reeds = Primitive {};
    reeds.materialIndex = 1;

    for (int i = 0; i < reedCount; ++i)
    {
        auto turn = static_cast<float>(i) * 2.39996f;
        auto radius = 3.5f + 0.9f * std::abs(std::sin(static_cast<float>(i) * 12.9f));
        auto foot = Vec3 {radius * std::cos(turn), 0.f, radius * std::sin(turn)};
        foot.y = groundHeight(foot.x, foot.z);
        auto across = Vec3 {std::sin(turn * 3.f), 0.f, std::cos(turn * 3.f)} * 0.025f;
        auto height = 0.35f + 0.25f * std::abs(std::cos(turn * 7.f));
        auto first = reeds.vertices.size();
        appendParallelogram(reeds, foot, across, {0.f, height, 0.f});

        for (int corner = first; corner < reeds.vertices.size(); ++corner)
        {
            auto& vertex = reeds.vertices[corner];
            auto isTip = vertex.position.y > foot.y + 0.5f * height;
            vertex.uv1 = {isTip ? 1.f : 0.f, turn - std::floor(turn)};
        }
    }

    return reeds;
}
} // namespace

float groundHeight(float x, float z)
{
    auto radius = std::hypot(x, z);

    if (radius < poolRadius)
        return -0.7f * (1.f - radius * radius / (poolRadius * poolRadius));

    auto out = radius - poolRadius;
    return 0.12f * out + 0.012f * out * out;
}

Vec3 blockPlace(int index)
{
    auto turn = std::numbers::pi_v<float> * (1.18f + 0.21f * static_cast<float>(index));
    auto x = 5.2f * std::cos(turn);
    auto z = 5.2f * std::sin(turn);
    return {x, groundHeight(x, z), z};
}

Vec3 blockColour(int index)
{
    constexpr auto colours = Array<Vec3, blockCount> {Vec3 {1.f, 0.55f, 0.12f},
                                                      Vec3 {0.95f, 0.25f, 0.6f},
                                                      Vec3 {0.5f, 0.4f, 1.f},
                                                      Vec3 {0.2f, 0.85f, 0.9f}};
    return colours[index];
}

Model makeGround()
{
    auto model = Model {};
    auto ground = makeMaterial("ground", {1.f, 1.f, 1.f}, 0.85f);
    ground.baseColourTexture.textureIndex =
        addCheckTexture(model, {0.55f, 0.52f, 0.42f}, {0.32f, 0.38f, 0.26f}, 2);
    ground.baseColourTexture.srgb = true;
    model.materials.add(ground);

    auto reeds = makeMaterial("reeds.sway", {0.16f, 0.3f, 0.09f}, 0.7f);
    reeds.doubleSided = true;
    model.materials.add(reeds);

    addNode(model, "ground", addMesh(model, makeBowl(), "bowl"), {});
    addNode(model, "reeds", addMesh(model, makeReeds(), "reeds"), {});
    return model;
}

Model makeBlocks()
{
    auto model = Model {};
    auto stone = makeMaterial("stone", {1.f, 1.f, 1.f}, 0.6f);
    stone.baseColourTexture.textureIndex =
        addCheckTexture(model, {0.6f, 0.6f, 0.63f}, {0.4f, 0.4f, 0.44f}, 4);
    stone.baseColourTexture.srgb = true;
    model.materials.add(stone);

    for (int i = 0; i < blockCount; ++i)
    {
        auto number = std::to_string(i);
        auto glyph = makeMaterial("glyph." + number, {0.02f, 0.02f, 0.02f}, 0.4f);
        glyph.emissiveFactor = blockColour(i);
        model.materials.add(glyph);

        auto height = 2.6f - 0.3f * static_cast<float>(i);
        auto block = Primitive {};
        block.materialIndex = 0;
        appendBox(block, {0.f, height * 0.5f, 0.f}, {0.9f, height, 0.5f});

        auto inlay = Primitive {};
        inlay.materialIndex = 1 + i;
        appendBox(inlay, {0.f, height * 0.6f, 0.25f}, {0.16f, height * 0.5f, 0.03f});
        appendBox(inlay, {0.f, height * 0.6f, 0.25f}, {0.5f, 0.12f, 0.03f});

        auto mesh = addMesh(model, block, "block." + number);
        model.meshes[mesh].primitives.add(inlay);
        model.meshes[mesh].bounds.include(inlay.bounds);

        auto place = blockPlace(i);
        auto node = addNode(model, "block." + number, mesh, place);
        model.nodes[node].local.rotation = Quat::fromAxisAngle(
            {0.f, 1.f, 0.f}, std::atan2(-place.x, -place.z));
    }

    return model;
}

Model makeFigureAndBoxes()
{
    auto model = Model {};
    model.materials.add(makeMaterial("figure", {0.75f, 0.2f, 0.1f}, 0.35f));
    auto crate = makeMaterial("crate", {1.f, 1.f, 1.f}, 0.7f);
    crate.baseColourTexture.textureIndex =
        addCheckTexture(model, {0.85f, 0.7f, 0.4f}, {0.5f, 0.32f, 0.16f}, 3);
    crate.baseColourTexture.srgb = true;
    model.materials.add(crate);

    auto parent = -1;

    for (int i = 0; i < figureParts; ++i)
    {
        auto width = 0.42f - 0.06f * static_cast<float>(i);
        auto part = Primitive {};
        part.materialIndex = 0;
        appendBox(part,
                  {0.f, figureSegment * 0.5f, 0.f},
                  {width, figureSegment * 0.92f, width});
        auto name = "figure." + std::to_string(i);
        parent = addNode(model,
                         name,
                         addMesh(model, part, name),
                         {0.f, i == 0 ? 0.f : figureSegment, 0.f},
                         parent);
    }

    auto box = Primitive {};
    box.materialIndex = 1;
    appendBox(box, {}, {0.34f, 0.34f, 0.34f});
    auto boxMesh = addMesh(model, box, "crate");

    for (int i = 0; i < looseBoxCount; ++i)
        addNode(model,
                "rock." + std::to_string(i),
                boxMesh,
                {-static_cast<float>(i), 0.f, 0.f});

    return model;
}
} // namespace Litho::Render::Demo
