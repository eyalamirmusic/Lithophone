#include <litho_Camera/Rig.h>
#include <litho_Core/Layout.h>
#include <litho_Core/Terrain.h>
#include <litho_Preview/Preview.h>

#include <string_view>
#include <vector>

// --show title, follow (use --time 6) or finale (use --time 12). Pip's marker
// stands where he is at those times.
namespace
{
using namespace Litho;
using EACPModels::Material;
using EACPModels::Mesh;
using EACPModels::Model;
using EACPModels::Node;
using EACPModels::Primitive;
using EACPModels::Vertex;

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
    switch (surfaceAt(x, z))
    {
        case Surface::Water:
            return {0.05f, 0.18f, 0.30f, 1.f};
        case Surface::Pebbles:
            return {0.42f, 0.36f, 0.27f, 1.f};
        case Surface::Stone:
            return {0.32f, 0.31f, 0.31f, 1.f};
        default:
            return {0.10f, 0.22f, 0.05f, 1.f};
    }
}

Primitive makeTerrain(int material)
{
    constexpr auto cells = 300;
    constexpr auto side = cells + 1;

    auto terrain = Primitive {.materialIndex = material};

    for (auto row = 0; row < side; ++row)
        for (auto column = 0; column < side; ++column)
        {
            auto x = Layout::terrainRadius * (2.f * (float) column / cells - 1.f);
            auto z = Layout::terrainRadius * (2.f * (float) row / cells - 1.f);

            auto vertex = Vertex {};
            vertex.position = groundPoint(x, z);
            vertex.normal = groundNormal(x, z);
            vertex.tangent = {1.f, 0.f, 0.f, 1.f};
            vertex.colour = groundColour(x, z);
            terrain.vertices.add(vertex);
            terrain.bounds.include(vertex.position);
        }

    for (auto row = 0; row < cells; ++row)
        for (auto column = 0; column < cells; ++column)
        {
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

void addMarker(Model& model,
               const Vec3& place,
               float width,
               float height,
               const Vec3& colour)
{
    auto w = width;
    auto h = height;
    auto e = 0.5f * width;

    auto box = Primitive {.materialIndex = addMaterial(
                              model, {colour.x, colour.y, colour.z, 1.f}, colour * 0.3f)};
    appendParallelogram(box, {-e, 0, e}, {w, 0, 0}, {0, h, 0});
    appendParallelogram(box, {e, 0, -e}, {-w, 0, 0}, {0, h, 0});
    appendParallelogram(box, {e, 0, e}, {0, 0, -w}, {0, h, 0});
    appendParallelogram(box, {-e, 0, -e}, {0, 0, w}, {0, h, 0});
    appendParallelogram(box, {-e, h, e}, {w, 0, 0}, {0, 0, -w});
    addObject(model, box, place);
}

constexpr auto runStart = 3.5f;

// In from the start and past the third stone, still running at six seconds.
Camera::Target pipAt(float time)
{
    auto run = std::clamp(time - runStart, 0.f, 2.5f);
    auto direction = normalize(Vec3 {-0.55f, 0.f, -0.45f});
    auto place = Layout::playerStart() + direction * (run * Pip::runSpeed);
    auto moving = time > runStart && time <= 6.02f;

    return {.position = groundPoint(place.x, place.z),
            .velocity = moving ? direction * Pip::runSpeed : Vec3 {},
            .facingYaw = moving ? Camera::headingOf(direction) : pi};
}

struct Show
{
    std::string_view name = "title";
    Camera::Rig rig {Camera::Settings::forHollow()};
    float clock = 0.f;

    void advance(float dt)
    {
        auto passes = [&](float moment)
        { return clock <= moment && clock + dt > moment; };

        if (name != "title" && passes(0.2f))
            rig.setMode(Camera::Mode::Intro, 3.f);

        if (name == "finale" && passes(6.2f))
            rig.setMode(Camera::Mode::Finale, 5.f);

        clock += dt;
        rig.update(pipAt(name == "title" ? 0.f : clock), {}, dt);
    }
};
} // namespace

int main(int argc, char** argv)
{
    auto show = Show {};
    auto args = std::vector<char*> {};

    for (auto i = 0; i < argc; ++i)
    {
        if (std::string_view {argv[i]} == "--show" && i + 1 < argc)
            show.name = argv[++i];
        else
            args.push_back(argv[i]);
    }

    auto scene = Preview::Scene {.title = "Lithophone Camera"};
    auto& model = scene.model;

    addObject(model, makeTerrain(addMaterial(model, {1, 1, 1, 1})), {});

    for (const auto& stone: stones())
        addMarker(model, stone.position, 0.9f, stone.height, stone.glyphColour);

    addMarker(model,
              heart().position,
              Layout::heartBaseWidth,
              heart().height,
              heart().glyphColour);
    addMarker(model,
              pipAt(show.name == "title" ? 0.f : 6.f).position,
              2.f * Pip::capsuleRadius,
              Pip::height,
              {0.9f, 0.9f, 0.9f});

    auto finale = show.name == "finale";
    scene.sun = {.elevationDegrees = finale ? 9.f : 35.f,
                 .azimuthDegrees = finale ? 86.f : 40.f};

    scene.onFrame = [&show](Preview::Frame& frame)
    {
        if (frame.delta > 0.f)
            show.advance(frame.delta);

        const auto& pose = show.rig.pose();
        frame.camera = {pose.eye, pose.lookAt, pose.verticalFovDegrees};
    };

    return Preview::run((int) args.size(), args.data(), std::move(scene));
}
