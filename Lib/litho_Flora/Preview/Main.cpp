#include <litho_Core/Layout.h>
#include <litho_Core/Terrain.h>
#include <litho_Flora/Flora.h>
#include <litho_Kit/Kit.h>
#include <litho_Preview/Preview.h>

#include <chrono>
#include <cstdio>
#include <string_view>
#include <vector>

// Its own flags, before the harness's: --no-grass, --no-flora, --night.
namespace
{
using namespace Litho;

struct Choices
{
    bool grass = true;
    bool flora = true;
    bool night = false;
};

int addSoil(EACPModels::Model& model)
{
    auto clods = Kit::fbm(512, {.cells = 9, .octaves = 7, .gain = 0.62f, .seed = 5});
    auto surface = Kit::Surface {.name = "soil"};
    surface.height = clods;
    surface.relief = 0.05f;
    surface.occlusion = Kit::occlusion(clods, 0.02f, 4.f);
    surface.albedo = Kit::ramp(clods,
                               {{0.2f, Kit::srgb(0x2c2419)},
                                {0.5f, Kit::srgb(0x4b3f2c)},
                                {0.8f, Kit::srgb(0x6a5b42)}});
    surface.roughness = Kit::remap(clods, 0.8f, 1.f);
    return Kit::addMaterial(model, Kit::bake(surface));
}

void addStandIns(EACPModels::Model& model)
{
    auto ground = Kit::makeHeightGrid(
        {.minimum = {-32.f, -32.f},
         .maximum = {32.f, 32.f},
         .columns = 400,
         .rows = 400,
         .height = [](float x, float z) { return groundHeight(x, z); },
         .uvPerMetre = 0.7f});
    Kit::multiplyColour(ground,
                        [](const EACPModels::Vertex& vertex)
                        {
                            auto x = vertex.position.x;
                            auto z = vertex.position.z;
                            auto green = 0.75f * grassDensity(x, z);
                            auto stone = flagstoneMask(x, z);
                            auto colour = lerp(Vec3 {1.4f, 1.3f, 1.2f},
                                               Vec3 {0.95f, 1.45f, 0.6f},
                                               green / 0.75f);
                            colour = lerp(colour, Vec3 {3.f, 3.2f, 3.6f}, stone);
                            return EACPModels::Vec4 {colour.x, colour.y, colour.z, 1.f};
                        });
    Kit::addObject(model, "ground", std::move(ground), addSoil(model));

    auto water = Kit::makeCylinder({.bottomRadius = 6.9f,
                                    .topRadius = 6.9f,
                                    .height = 0.02f,
                                    .bevel = 0.f});
    Kit::addObject(model,
                   "water",
                   std::move(water),
                   Kit::addMaterial(model, "water", {0.01f, 0.03f, 0.035f}, 0.06f),
                   {.translation = {0.f, -0.01f, 0.f}});

    auto stone = Kit::addMaterial(model, "standIn", {0.25f, 0.24f, 0.23f}, 0.8f);

    for (auto& info: stones())
        Kit::addObject(model,
                       "standIn",
                       Kit::makeRoundedBox({.size = {0.9f, info.height, 0.6f}}),
                       stone,
                       {.translation = info.position + Vec3 {0.f, info.height * 0.5f, 0.f},
                        .rotation = Quat::fromAxisAngle({0, 1, 0}, -info.azimuth)});
}

void printCounts(const EACPModels::Model& model)
{
    auto report = [&](std::string_view prefix)
    {
        auto nodes = Kit::findNodesWithPrefix(model, prefix);
        auto placed = 0;
        auto triangles = 0;

        for (auto index: nodes)
        {
            auto& node = model.nodes[index];
            auto copies = std::max(node.instances.size(), 1);
            placed += copies;

            for (auto& primitive: model.meshes[node.meshIndex].primitives)
                triangles += copies * primitive.indices.size() / 3;
        }

        std::printf("%-12s nodes %3d instances %5d triangles %7d\n",
                    std::string {prefix}.c_str(),
                    nodes.size(),
                    placed,
                    triangles);
    };

    for (auto* prefix:
         {"grass.", "reeds.", "flower.", "clover.", "fern.", "shroom.", "chimeTree", "chime."})
        report(prefix);

    std::printf("textures %d images %d materials %d\n",
                model.textures.size(),
                model.images.size(),
                model.materials.size());
}

Choices takeChoices(std::vector<char*>& arguments)
{
    auto choices = Choices {};
    auto take = [&](std::string_view flag)
    { return std::erase_if(arguments, [&](char* text) { return flag == text; }) > 0; };

    choices.grass = !take("--no-grass");
    choices.flora = !take("--no-flora");
    choices.night = take("--night");
    return choices;
}
} // namespace

int main(int argc, char** argv)
{
    auto arguments = std::vector<char*> {argv, argv + argc};
    auto choices = takeChoices(arguments);
    auto scene = Preview::Scene {.title = "Flora"};

    if (choices.flora)
    {
        auto begin = std::chrono::steady_clock::now();
        auto content = Flora::build();
        auto seconds = std::chrono::duration<double>(std::chrono::steady_clock::now()
                                                     - begin);
        std::printf("built in %.0f ms\n", seconds.count() * 1000.0);
        printCounts(content.model);

        if (!choices.grass)
            for (auto index: Kit::findNodesWithPrefix(content.model, "grass."))
                content.model.nodes[index].meshIndex = -1;

        scene.model = std::move(content.model);
    }

    addStandIns(scene.model);

    auto start = Layout::playerStart();
    scene.camera.eye = {start.x, start.y + 1.6f, start.z + 1.5f};
    scene.camera.target = {0.f, 0.6f, 0.f};
    scene.camera.fovDegrees = 50.f;
    scene.sun.elevationDegrees = 9.f;
    scene.sun.azimuthDegrees = 85.f;

    if (choices.night)
    {
        scene.sun.elevationDegrees = -3.f;
        scene.options.autoExposure.enabled = false;
        scene.options.exposure = 9.f;
    }

    scene.options.wind.enabled = true;
    scene.options.wind.heading = {-1.f, 0.35f};

    scene.onFrame = [ready = false](Preview::Frame& frame) mutable
    {
        if (!std::exchange(ready, true))
            for (auto& material: frame.model.materials)
                if (material.name.ends_with(".sway"))
                    EACPModels::Render::letSway(
                        frame.gpuModel, frame.model, {material.name});
    };

    return Preview::run((int) arguments.size(), arguments.data(), std::move(scene));
}
