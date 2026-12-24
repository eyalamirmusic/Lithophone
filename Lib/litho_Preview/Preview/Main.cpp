#include "CornerMark.h"
#include "GroundRing.h"

#include <litho_Preview/Preview.h>

using namespace EACPModels;

namespace
{
int addMaterial(Model& model, const Vec4& colour, float metallic, float roughness)
{
    auto material = Material {};
    material.baseColourFactor = colour;
    material.metallicFactor = metallic;
    material.roughnessFactor = roughness;
    model.materials.add(material);
    return model.materials.size() - 1;
}

int addObject(Model& model, const Primitive& primitive, const TRS& place)
{
    auto mesh = Mesh {};
    mesh.bounds = primitive.bounds;
    mesh.primitives.add(primitive);
    model.meshes.add(mesh);

    auto node = Node {};
    node.meshIndex = model.meshes.size() - 1;
    node.local = place;
    model.nodes.add(node);
    return model.nodes.size() - 1;
}

Primitive makeGround(int material)
{
    auto ground = Primitive {.materialIndex = material};
    appendParallelogram(ground, {-300, 0, 300}, {600, 0, 0}, {0, 0, -600});
    return ground;
}

Primitive makeCube(int material)
{
    auto cube = Primitive {.materialIndex = material};
    appendParallelogram(cube, {-1, -1, 1}, {2, 0, 0}, {0, 2, 0});
    appendParallelogram(cube, {1, -1, -1}, {-2, 0, 0}, {0, 2, 0});
    appendParallelogram(cube, {1, -1, 1}, {0, 0, -2}, {0, 2, 0});
    appendParallelogram(cube, {-1, -1, -1}, {0, 0, 2}, {0, 2, 0});
    appendParallelogram(cube, {-1, 1, 1}, {2, 0, 0}, {0, 0, -2});
    appendParallelogram(cube, {-1, -1, -1}, {2, 0, 0}, {0, 0, 2});
    return cube;
}
} // namespace

int main(int argc, char** argv)
{
    auto scene = Litho::Preview::Scene {.title = "Preview Demo"};
    auto& model = scene.model;

    auto stone = addMaterial(model, {0.42f, 0.40f, 0.37f, 1}, 0.f, 0.85f);
    auto gold = addMaterial(model, {1.f, 0.72f, 0.3f, 1}, 1.f, 0.16f);
    auto clay = addMaterial(model, {0.62f, 0.13f, 0.08f, 1}, 0.f, 0.8f);
    auto glow = addMaterial(model, {0.02f, 0.02f, 0.02f, 1}, 0.f, 0.5f);
    model.materials[glow].emissiveFactor = {0.1f, 0.65f, 1.f};
    model.materials[glow].emissiveStrength = 14.f;

    addObject(model, makeGround(stone), {});
    addObject(model,
              makeUvSphere({.segments = 96, .rings = 48, .materialIndex = gold}),
              {.translation = {-1.3f, 1.f, 0.f}});
    auto boxPlace =
        TRS {.translation = {1.3f, 0.6f, -0.4f}, .scale = {0.6f, 0.6f, 0.6f}};
    auto box = addObject(model, makeCube(clay), boxPlace);
    addObject(model,
              makeUvSphere({.radius = 0.3f, .materialIndex = glow}),
              {.translation = {0.5f, 0.3f, 1.3f}});

    scene.onFrame = [box](Litho::Preview::Frame& frame)
    {
        auto pose = restPose(frame.model);
        pose.locals[box].rotation =
            Quat::fromAxisAngle({0, 1, 0}, 0.5f + frame.time);
        frame.pose.update(frame.model, pose);
    };

    auto ring = GroundRing {};
    scene.options.effects.add(&ring);
    scene.beforeRender = [&ring](eacp::GPU::Frame&, Litho::Preview::Frame& frame)
    { ring.inverseViewProjection = frame.view.inverseViewProjection; };

    auto mark = CornerMark {};
    scene.afterRender = [&mark](eacp::GPU::Frame& gpuFrame, Litho::Preview::Frame&)
    { mark.drawOver(gpuFrame); };

    return Litho::Preview::run(argc, argv, std::move(scene));
}
