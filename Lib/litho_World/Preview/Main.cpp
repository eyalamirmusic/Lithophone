#include <litho_World/World.h>

#include <litho_Core/Layout.h>
#include <litho_Kit/Kit.h>
#include <litho_Preview/Preview.h>

#include <chrono>
#include <cstdio>

namespace
{
namespace Kit = Litho::Kit;
namespace Layout = Litho::Layout;

void addStandIn(Kit::Model& model, const Litho::StoneInfo& stone, float width)
{
    auto size = Litho::Vec3 {width, stone.height, 0.7f * width};
    auto material = Kit::addMaterial(model, "standIn", {0.2f, 0.2f, 0.21f}, 0.8f);
    auto place = stone.position;
    place.y += 0.5f * stone.height - 0.1f;

    Kit::addObject(model,
                   "standIn",
                   Kit::makeRoundedBox({.size = size, .bevel = 0.08f}),
                   material,
                   {.translation = place});
}

void report(const Litho::World::Content& content, double milliseconds)
{
    auto triangles = 0;

    for (const auto& node: content.model.nodes)
        if (node.meshIndex >= 0)
            for (const auto& primitive: content.model.meshes[node.meshIndex].primitives)
                triangles += primitive.indices.size() / 3
                             * std::max(1, (int) node.instances.size());

    std::printf("world: %.0f ms, %d triangles, %d nodes, %d images, %d boulders\n",
                milliseconds,
                triangles,
                (int) content.model.nodes.size(),
                (int) content.model.images.size(),
                (int) content.boulders.size());
}
} // namespace

int main(int argc, char** argv)
{
    using Clock = std::chrono::steady_clock;

    auto start = Clock::now();
    auto content = Litho::World::build();
    report(content,
           std::chrono::duration<double, std::milli>(Clock::now() - start).count());

    auto scene = Litho::Preview::Scene {.title = "Lithophone World"};
    scene.model = std::move(content.model);

    for (const auto& stone: Litho::stones())
        addStandIn(scene.model, stone, 1.f);

    addStandIn(scene.model, Litho::heart(), Layout::heartBaseWidth);

    auto eye = Layout::playerStart();
    eye.y += 1.6f;
    scene.camera = {.eye = eye, .target = {0.f, 2.4f, 0.f}, .fovDegrees = 55.f};
    scene.sun = {.elevationDegrees = 28.f, .azimuthDegrees = 70.f};

    return Litho::Preview::run(argc, argv, std::move(scene));
}
