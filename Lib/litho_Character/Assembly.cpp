#include "Assembly.h"

#include "Paint.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace Litho::Character
{
namespace
{
constexpr auto opaqueLooks = (int) Look::Glass;

Material glowing(std::string_view name, const Vec3& colour, float strength)
{
    auto material = Material {};
    material.name = name;
    material.baseColourFactor = {
        colour.x * 0.5f, colour.y * 0.5f, colour.z * 0.5f, 1.f};
    material.metallicFactor = 0.f;
    material.roughnessFactor = 0.35f;
    material.emissiveFactor = colour;
    material.emissiveStrength = strength;
    return material;
}

Material visorMaterial()
{
    auto material = Material {};
    material.name = "pip.visor";
    material.baseColourFactor = {0.008f, 0.011f, 0.015f, 1.f};
    material.metallicFactor = 0.f;
    material.roughnessFactor = 0.22f;
    material.clearcoat =
        EACPModels::ClearcoatLayer {.factor = 1.f, .roughnessFactor = 0.03f};
    return material;
}

Material glassMaterial()
{
    auto material = Material {};
    material.name = "pip.glass";
    material.baseColourFactor = {1.f, 0.93f, 0.80f, 0.10f};
    material.metallicFactor = 0.f;
    material.roughnessFactor = 0.04f;
    material.alphaMode = EACPModels::AlphaMode::Blend;
    return material;
}

int addSet(Model& model, MaterialSet set, const std::string& name)
{
    set.material.name = name;
    return addMaterial(model, std::move(set));
}

void addMaterials(Model& model, const Settings& settings)
{
    auto size = settings.textureSize;
    auto half = size / 2;
    auto seed = settings.seed * 17U;
    addSet(model, makeBodyEnamel(size, settings.seed), "pip.enamel.body");
    addSet(model, makeHeadEnamel(size, settings.seed), "pip.enamel.head");
    addSet(model,
           makeBrass({.size = half,
                      .metal = srgb(0xe0b05a),
                      .tarnish = 0.42f,
                      .verdigris = 0.10f,
                      .seed = seed}),
           "pip.brass");
    addSet(model, makeSteel(half, seed), "pip.steel");
    addSet(model, makeRubber(half / 2, seed), "pip.rubber");
    addSet(model, makeLeather(half, seed), "pip.leather");
    addSet(model, makeWood(half, seed), "pip.wood");
    addSet(model, makeKnit(half, seed), "pip.knit");
    addMaterial(model, visorMaterial());
    addMaterial(model, glassMaterial());
    addMaterial(model, glowing(eyesMaterialName, {1.f, 0.50f, 0.12f}, 2.0f));
    addMaterial(model, glowing(lanternMaterialName, {1.f, 0.50f, 0.14f}, 5.f));
    addMaterial(model, glowing(bulbMaterialName, {1.f, 0.56f, 0.18f}, 4.f));
}
} // namespace

void Assembly::add(Joint joint, Look look, Primitive shape, const TRS& place)
{
    transform(shape, place);
    append(part((int) joint, (int) look), shape);
}

void Assembly::bakeContacts()
{
    auto whole = Primitive {};

    for (auto joint = 0; joint < jointCount; ++joint)
        for (auto look = 0; look < opaqueLooks; ++look)
            append(whole, transformed(part(joint, look), bindWorld((Joint) joint)));

    auto open = measureOcclusion(whole, {.rays = 40, .distance = 0.075f});
    auto index = 0;

    for (auto joint = 0; joint < jointCount; ++joint)
    {
        for (auto look = 0; look < opaqueLooks; ++look)
        {
            for (auto& vertex: part(joint, look).vertices)
            {
                auto light = std::clamp(open[index++] * 1.12f, 0.f, 1.f);
                auto shade = 0.16f + 0.84f * light;
                vertex.colour = vertex.colour
                                * Vec4 {shade,
                                        shade * (0.95f + 0.05f * light),
                                        shade * (0.90f + 0.10f * light),
                                        1.f};
            }
        }
    }
}

Model Assembly::finish(const Settings& settings)
{
    auto model = Model {};
    model.scenes.add(EACPModels::Scene {});
    model.scenes[0].name = "Pip";
    model.defaultScene = 0;
    addMaterials(model, settings);

    auto nodes = std::array<int, (std::size_t) jointCount> {};

    for (auto index = 0; index < jointCount; ++index)
    {
        auto joint = (Joint) index;
        auto label = std::string {name(joint)};
        auto primitives = Vector<Primitive> {};

        for (auto look = 0; look < lookCount; ++look)
        {
            auto& shape = part(index, look);

            if (shape.indices.empty())
                continue;

            shape.materialIndex = look;
            updateBounds(shape);
            primitives.add(std::move(shape));
        }

        auto mesh =
            primitives.empty() ? -1 : addMesh(model, label, std::move(primitives));
        auto above = parent(joint);
        auto aboveNode = above == Joint::Count ? -1 : nodes[(std::size_t) above];
        nodes[(std::size_t) index] =
            addNode(model, label, bindLocal(joint), aboveNode, mesh);
    }

    auto skin = EACPModels::Skin {};
    skin.name = scarfNodeName;

    for (auto index = 0; index < scarfCount; ++index)
    {
        auto joint = scarfJoint(index);
        auto bound = bindWorld(joint);
        skin.joints.add(nodes[(std::size_t) joint]);
        skin.inverseBindMatrices.add(
            Mat4::fromTRS(bound.translation, bound.rotation, bound.scale).inverted());
    }

    skin.skeletonRoot = skin.joints[0];
    model.skins.add(skin);

    scarf.materialIndex = (int) Look::Knit;
    updateBounds(scarf);
    auto label = std::string {scarfNodeName};
    auto mesh = addMesh(model, label, std::move(scarf));
    auto node = addNode(model, label, {}, nodes[(std::size_t) Joint::Root], mesh);
    model.nodes[node].skinIndex = 0;

    for (auto index = 0; index < model.nodes.size(); ++index)
    {
        auto& holder = model.nodes[index];

        if (holder.meshIndex < 0)
            continue;

        auto bound = index < jointCount ? bindWorld((Joint) index) : TRS {};

        for (auto& shape: model.meshes[holder.meshIndex].primitives)
            for (auto& vertex: shape.vertices)
                model.bounds.include(bound.translation + bound.rotation * vertex.position);
    }

    return model;
}

Content build(const Settings& settings)
{
    auto pip = Assembly {};
    addBody(pip);
    addHead(pip);
    addLimbs(pip);
    addMallet(pip);
    addScarf(pip);
    pip.bakeContacts();
    return {.model = pip.finish(settings)};
}
} // namespace Litho::Character
