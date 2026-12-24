#include <litho_Core/Noise.h>
#include <litho_Core/Terrain.h>
#include <litho_Kit/Kit.h>
#include <litho_Preview/Preview.h>
#include <litho_Stones/Stones.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace Litho;

namespace
{
int addGround(Kit::Model& model)
{
    auto ground = Kit::makeHeightGrid({.minimum = {-30.f, -30.f},
                                       .maximum = {30.f, 30.f},
                                       .columns = 480,
                                       .rows = 480,
                                       .height = groundHeight});
    Kit::multiplyColour(ground,
                        [](const Kit::Vertex& vertex)
                        {
                            auto& p = vertex.position;
                            auto wet = 1.f - smoothstep(0.f, 0.2f, p.y);
                            auto grass = grassDensity(p.x, p.z);
                            auto colour = lerp(Vec3 {0.11f, 0.085f, 0.06f},
                                               Vec3 {0.05f, 0.08f, 0.025f},
                                               grass);
                            colour = lerp(colour, Vec3 {0.05f, 0.045f, 0.04f}, wet);
                            colour = colour * (1.f + 0.4f * noise2({p.x * 3.f, p.z * 3.f}));
                            return Vec4 {colour.x, colour.y, colour.z, 1.f};
                        });
    auto material =
        Kit::addMaterial(model, "previewGround", {1.f, 1.f, 1.f}, 0.95f);
    return Kit::addObject(model, "previewGround", std::move(ground), material);
}
} // namespace

// --glow N sets every glyph and the crown to that emissive strength; --stone N
// looks at one stone (5 for the Heart), --view front|side|close|boss|pad|rocks|lineup.
int main(int argc, char** argv)
{
    auto glow = -1.f;
    auto stone = 0;
    auto view = std::string {"front"};
    auto rest = std::vector<char*> {};

    for (auto i = 0; i < argc; ++i)
    {
        auto flag = std::string {argv[i]};

        if (flag == "--glow" && i + 1 < argc)
            glow = (float) std::atof(argv[++i]);
        else if (flag == "--stone" && i + 1 < argc)
            stone = std::atoi(argv[++i]);
        else if (flag == "--view" && i + 1 < argc)
            view = argv[++i];
        else
            rest.push_back(argv[i]);
    }

    auto start = std::chrono::steady_clock::now();
    auto content = Stones::build({});
    auto took = std::chrono::duration<float>(std::chrono::steady_clock::now() - start);
    std::printf("build %.2f s\n", (double) took.count());

    auto scene = Preview::Scene {.title = "Stones"};
    scene.model = std::move(content.model);

    if (glow >= 0.f)
        for (auto& material: scene.model.materials)
            if (material.name.starts_with("glyph.") || material.name == "heart.crown")
                material.emissiveStrength = glow;

    addGround(scene.model);

    if (stone < 0 || stone >= Layout::stoneCount)
    {
        auto base = content.heart.basePosition;
        auto near = view == "close";
        scene.camera = {.eye = near ? base + Vec3 {1.2f, 1.2f, 1.6f}
                                    : Vec3 {2.2f, 1.7f, 7.3f},
                        .target = near ? base + Vec3 {0.f, 3.f, 0.f}
                                       : base + Vec3 {0.f, 2.5f, 0.f},
                        .fovDegrees = near ? 60.f : 45.f};
    }
    else if (view == "lineup")
    {
        // Side by side from the front, and behind them from the back.
        auto origin = Vec3 {0.f, 0.f, 200.f};

        for (auto i = 0; i < Layout::stoneCount; ++i)
        {
            auto index = Kit::findNode(scene.model, "stone." + std::to_string(i));
            auto along = 1.75f * ((float) i - 2.f);
            auto& front = scene.model.nodes[index].local;
            front.translation = origin + Vec3 {along, 0.f, 0.f};
            front.rotation = Quat::fromAxisAngle({0, 1, 0}, 0.35f);
            auto back = TRS {.translation = origin + Vec3 {along, 3.f, -2.f},
                             .rotation = Quat::fromAxisAngle({0, 1, 0}, pi - 0.5f)};
            auto mesh = scene.model.nodes[index].meshIndex;
            Kit::addNode(scene.model, "back." + std::to_string(i), back, -1, mesh);
        }

        scene.camera = {.eye = origin + Vec3 {0.f, 3.2f, 16.f},
                        .target = origin + Vec3 {0.f, 2.9f, 0.f},
                        .fovDegrees = 27.f};
        scene.sun = {.elevationDegrees = 35.f, .azimuthDegrees = -48.f};
    }
    else
    {
        auto& desc = content.stones[(std::size_t) stone];
        auto turn = Quat::fromAxisAngle({0, 1, 0}, desc.yaw);
        auto at = [&](const Vec3& local) { return desc.basePosition + turn * local; };
        auto middle = Vec3 {0.f, 0.5f * desc.height, 0.f};
        scene.camera = {.eye = at({1.1f, 1.5f, 4.6f}), .target = at(middle)};

        if (view == "side")
            scene.camera.eye = at({-3.6f, 1.6f, -2.6f});
        else if (view == "close")
            scene.camera = {.eye = at({0.75f, 1.35f, 1.65f}),
                            .target = desc.glyphCentre};
        else if (view == "boss")
            scene.camera = {.eye = at({0.45f, 1.05f, 1.1f}),
                            .target = desc.strikePoint};
        else if (view == "pad")
            scene.camera = {.eye = at({1.6f, 2.6f, 3.4f}),
                            .target = at({0.3f, 0.f, 1.f}),
                            .fovDegrees = 45.f};
        else if (view == "rocks")
        {
            auto& rock = content.rocks[(std::size_t) stone * 8].position;
            auto away = normalize(rock - desc.basePosition);
            scene.camera = {.eye = rock + away * 1.6f + Vec3 {0.f, 1.1f, 0.f},
                            .target = rock};
        }

        // Low, raking across the carved face.
        auto side = turn * normalize(Vec3 {-1.f, 0.f, 0.75f});
        scene.sun.azimuthDegrees = degrees(std::atan2(side.x, side.z));
        scene.sun.elevationDegrees = 24.f;
    }

    return Preview::run((int) rest.size(), rest.data(), std::move(scene));
}
