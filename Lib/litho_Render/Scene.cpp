#include "Scene.h"

#include "ModelMerging.h"

#include <EACPModels/Scene/SceneBuilding.h>
#include <EACPModelsRender/PbrBinding.h>
#include <EACPModelsRender/Wind/SwayingMaterials.h>

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>

namespace Litho::Render
{
using namespace EACPModels;

namespace
{
constexpr auto swaySuffix = std::string_view {".sway"};

bool isSameLight(const PunctualLight& a, const PunctualLight& b)
{
    return a.type == b.type && a.direction == b.direction && a.colour == b.colour
           && a.intensity == b.intensity && a.castsShadows == b.castsShadows;
}
} // namespace

void Scene::add(Model part)
{
    if (isPrepared)
        throw std::runtime_error("Scene::add: the scene is already uploaded");

    mergeInto(merged, std::move(part));
}

void Scene::prepare()
{
    if (isPrepared)
        return;

    isPrepared = true;
    merged.bounds = sceneBounds(merged);
    modelLights = gatherSceneLights(merged);
    hierarchy = NodeHierarchy {merged.nodes};
    posed.nodeWorldMatrices = hierarchy.getWorlds();
    posed.skinPalettes.resize(merged.nodes.size());

    for (int i = 0; i < merged.nodes.size(); ++i)
        if (merged.nodes[i].meshIndex >= 0 && merged.nodes[i].skinIndex >= 0)
            skinnedNodes.add(SkinnedNode {i, merged.nodes[i].skinIndex, {}});

    for (auto& skinned: skinnedNodes)
    {
        skinned.palette.resize(merged.skins[skinned.skin].joints.size());
        refreshPalette(skinned);
        posed.skinPalettes[skinned.node] = skinned.palette;
    }
}

bool Scene::upload()
{
    prepare();
    uploaded = EACPModels::Render::GpuModel::upload(merged);
    uploaded.usesDefaultLightRig = false;

    for (const auto& candidate: merged.materials)
        if (candidate.name.ends_with(swaySuffix))
            EACPModels::Render::letSway(uploaded, merged, {candidate.name});

    lightsChanged = true;
    commit();
    return uploaded.isValid();
}

NodeHandle Scene::node(std::string_view name) const
{
    return {name.empty() ? -1 : findNode(merged, name)};
}

MaterialHandle Scene::material(std::string_view name) const
{
    for (int i = 0; i < merged.materials.size(); ++i)
        if (!name.empty() && merged.materials[i].name == name)
            return {i};

    return {};
}

Vector<NodeHandle> Scene::nodesWithPrefix(std::string_view prefix) const
{
    auto found = Vector<NodeHandle> {};

    for (int i = 0; i < merged.nodes.size(); ++i)
        if (merged.nodes[i].name.starts_with(prefix))
            found.add({i});

    // Shorter first puts numbers without leading zeroes in order.
    std::stable_sort(found.begin(),
                     found.end(),
                     [&](NodeHandle a, NodeHandle b)
                     {
                         const auto& first = merged.nodes[a.index].name;
                         const auto& second = merged.nodes[b.index].name;
                         return first.size() != second.size()
                                    ? first.size() < second.size()
                                    : first < second;
                     });

    return found;
}

void Scene::setLocal(NodeHandle node, const TRS& local)
{
    if (contains(node))
        hierarchy.setLocal(node.index, local);
}

void Scene::setWorld(NodeHandle node, const Mat4& world)
{
    if (contains(node))
        hierarchy.setWorld(node.index, world);
}

void Scene::setEmissive(MaterialHandle material,
                        const Vec3& radiance,
                        float reflectedScale)
{
    EACPModels::Render::setEmissiveFactor(
        uploaded, material.index, radiance, reflectedScale);
}

void Scene::setLights(eacp::Span<const PunctualLight> lights)
{
    lightsChanged = lightsChanged || !lights.empty() || !changingLights.empty();
    changingLights.clear();

    for (const auto& light: lights)
        changingLights.add(light);
}

void Scene::setKeyLight(const PunctualLight& light)
{
    if (keyLight && isSameLight(*keyLight, light))
        return;

    keyLight = light;
    lightsChanged = true;
}

int Scene::commit()
{
    auto placed = hierarchy.update();

    if (placed > 0)
        for (auto& skinned: skinnedNodes)
            if (hasMoved(skinned))
                refreshPalette(skinned);

    commitLights();
    return placed;
}

TRS Scene::local(NodeHandle node) const
{
    return contains(node) ? hierarchy.getLocal(node.index) : TRS {};
}

Mat4 Scene::world(NodeHandle node) const
{
    return contains(node) ? hierarchy.getWorld(node.index) : Mat4 {};
}

bool Scene::contains(NodeHandle node) const
{
    return node.index >= 0 && node.index < hierarchy.size();
}

bool Scene::hasMoved(const SkinnedNode& skinned) const
{
    const auto& joints = merged.skins[skinned.skin].joints;
    return hierarchy.hasMoved(skinned.node)
           || std::any_of(joints.begin(),
                          joints.end(),
                          [&](int joint) { return hierarchy.hasMoved(joint); });
}

void Scene::refreshPalette(SkinnedNode& skinned) const
{
    const auto& skin = merged.skins[skinned.skin];
    auto toMesh = hierarchy.getWorld(skinned.node).inverted();

    for (int i = 0; i < skin.joints.size(); ++i)
    {
        auto joint = toMesh * hierarchy.getWorld(skin.joints[i]);
        skinned.palette[i] = i < skin.inverseBindMatrices.size()
                                 ? joint * skin.inverseBindMatrices[i]
                                 : joint;
    }
}

void Scene::commitLights()
{
    if (!lightsChanged || !uploaded.isValid())
        return;

    auto lights = Vector<PunctualLight> {};

    if (keyLight)
        lights.add(*keyLight);

    for (const auto& light: changingLights)
        lights.add(light);

    for (const auto& light: modelLights)
        lights.add(light);

    EACPModels::Render::replaceLights(uploaded, lights);
    lightsChanged = false;
}
} // namespace Litho::Render
