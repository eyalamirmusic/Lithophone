#include <litho_Core/Layout.h>
#include <litho_Core/Terrain.h>
#include <litho_Preview/Preview.h>

using namespace EACPModels;

namespace
{
namespace Layout = Litho::Layout;

int addMaterial(Model& model, const Vec4& colour, const Vec3& glow = {})
{
    auto material = Material {};
    material.baseColourFactor = colour;
    material.metallicFactor = 0.f;
    material.roughnessFactor = 0.9f;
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

Vec4 groundColour(float x, float z)
{
    auto colour = Vec3 {};

    switch (Litho::surfaceAt(x, z))
    {
        case Litho::Surface::Water:
            colour = {0.05f, 0.18f, 0.30f};
            break;
        case Litho::Surface::Pebbles:
            colour = {0.42f, 0.36f, 0.27f};
            break;
        case Litho::Surface::Stone:
            colour = Vec3 {0.26f, 0.25f, 0.25f}
                     + Vec3 {0.2f, 0.2f, 0.2f} * Litho::flagstoneMask(x, z);
            break;
        case Litho::Surface::Grass:
        {
            auto earth = Vec3 {0.24f, 0.17f, 0.10f};
            auto grass = Vec3 {0.08f, 0.22f, 0.04f};
            colour = Litho::lerp(earth, grass, Litho::grassDensity(x, z));
            break;
        }
    }

    return {colour.x, colour.y, colour.z, 1.f};
}

Primitive makeTerrain(int material)
{
    constexpr auto cells = 420;
    constexpr auto side = cells + 1;
    constexpr auto extent = Layout::terrainRadius;

    auto terrain = Primitive {.materialIndex = material};
    terrain.vertices.reserve(side * side);
    terrain.indices.reserve(cells * cells * 6);

    for (auto row = 0; row < side; ++row)
        for (auto column = 0; column < side; ++column)
        {
            auto x = extent * (2.f * (float) column / cells - 1.f);
            auto z = extent * (2.f * (float) row / cells - 1.f);

            auto vertex = Vertex {};
            vertex.position = Litho::groundPoint(x, z);
            vertex.normal = Litho::groundNormal(x, z);
            vertex.tangent = {1.f, 0.f, 0.f, 1.f};
            vertex.colour = groundColour(x, z);
            terrain.vertices.add(vertex);
            terrain.bounds.include(vertex.position);
        }

    auto inside = [](int row, int column)
    {
        auto x = (float) column / cells * 2.f - 1.f;
        auto z = (float) row / cells * 2.f - 1.f;
        return x * x + z * z <= 1.f;
    };

    for (auto row = 0; row < cells; ++row)
        for (auto column = 0; column < cells; ++column)
        {
            if (!inside(row, column) || !inside(row + 1, column + 1))
                continue;

            auto corner = (std::uint32_t) (row * side + column);

            for (auto index: {corner,
                              corner + side,
                              corner + 1,
                              corner + 1,
                              corner + side,
                              corner + side + 1})
                terrain.indices.add(index);
        }

    return terrain;
}

// Stands on the ground at the node's origin.
Primitive makeMarker(float width, float height, int material)
{
    auto w = width;
    auto h = height;
    auto e = 0.5f * width;

    auto box = Primitive {.materialIndex = material};
    appendParallelogram(box, {-e, 0, e}, {w, 0, 0}, {0, h, 0});
    appendParallelogram(box, {e, 0, -e}, {-w, 0, 0}, {0, h, 0});
    appendParallelogram(box, {e, 0, e}, {0, 0, -w}, {0, h, 0});
    appendParallelogram(box, {-e, 0, -e}, {0, 0, w}, {0, h, 0});
    appendParallelogram(box, {-e, h, e}, {w, 0, 0}, {0, 0, -w});
    return box;
}

void addMarker(Model& model,
               const Vec3& place,
               float width,
               float height,
               const Vec3& colour)
{
    auto material = addMaterial(model, {colour.x, colour.y, colour.z, 1.f}, colour);
    addObject(model, makeMarker(width, height, material), place);
}
} // namespace

int main(int argc, char** argv)
{
    auto scene = Litho::Preview::Scene {.title = "Lithophone Terrain"};
    auto& model = scene.model;

    addObject(model, makeTerrain(addMaterial(model, {1, 1, 1, 1})), {});

    for (const auto& stone: Litho::stones())
        addMarker(model, stone.position, 0.9f, stone.height, stone.glyphColour);

    const auto& heart = Litho::heart();
    addMarker(model,
              heart.position,
              Layout::heartBaseWidth,
              heart.height,
              heart.glyphColour);
    addMarker(model,
              Layout::chimeTreePosition(),
              0.4f,
              Layout::chimeTreeHeight,
              {0.25f, 0.12f, 0.05f});
    addMarker(model,
              Layout::playerStart(),
              2.f * Litho::Pip::capsuleRadius,
              Litho::Pip::height,
              {0.9f, 0.9f, 0.9f});

    scene.camera = {.eye = {-38.f, 42.f, 42.f}, .target = {2.f, 1.f, 0.f}};
    scene.sun = {.elevationDegrees = 40.f, .azimuthDegrees = 60.f};

    return Litho::Preview::run(argc, argv, std::move(scene));
}
