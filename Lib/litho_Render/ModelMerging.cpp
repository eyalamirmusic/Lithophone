#include "ModelMerging.h"

#include <EACPModels/Scene/SceneTraversal.h>

#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>

namespace Litho::Render
{
using namespace EACPModels;

namespace
{
[[noreturn]] void fail(const std::string& reason)
{
    throw std::runtime_error("Scene::add: " + reason);
}

// Where one of the part's lists lands in the target's.
struct Placement
{
    template <typename List>
    static Placement of(const char* what, const List& target, const List& part)
    {
        return {
            what, static_cast<int>(target.size()), static_cast<int>(part.size())};
    }

    void remap(int& index) const
    {
        if (index >= count)
            fail(std::string {what} + " index " + std::to_string(index)
                 + " is outside the part's " + std::to_string(count));

        index = index < 0 ? -1 : index + offset;
    }

    void remap(Vector<int>& indices) const
    {
        for (auto& index: indices)
            remap(index);
    }

    const char* what = "";
    int offset = 0;
    int count = 0;
};

struct Placements
{
    Placements(const Model& target, const Model& part)
        : meshes(Placement::of("mesh", target.meshes, part.meshes))
        , materials(Placement::of("material", target.materials, part.materials))
        , textures(Placement::of("texture", target.textures, part.textures))
        , images(Placement::of("image", target.images, part.images))
        , samplers(Placement::of("sampler", target.samplers, part.samplers))
        , nodes(Placement::of("node", target.nodes, part.nodes))
        , skins(Placement::of("skin", target.skins, part.skins))
        , cameras(Placement::of("camera", target.cameras, part.cameras))
        , lights(Placement::of("light", target.lights, part.lights))
    {
    }

    Placement meshes;
    Placement materials;
    Placement textures;
    Placement images;
    Placement samplers;
    Placement nodes;
    Placement skins;
    Placement cameras;
    Placement lights;
};

template <typename Item>
void addClashes(const Vector<Item>& target,
                const Vector<Item>& part,
                const std::string& kind,
                std::string& clashes)
{
    auto taken = std::unordered_set<std::string_view> {};

    for (const auto& item: target)
        taken.insert(item.name);

    for (const auto& item: part)
        if (!item.name.empty() && !taken.insert(item.name).second)
            clashes += " " + kind + " '" + item.name + "'";
}

void refuseClashes(const Model& target, const Model& part)
{
    auto clashes = std::string {};
    addClashes(target.nodes, part.nodes, "node", clashes);
    addClashes(target.materials, part.materials, "material", clashes);

    if (!clashes.empty())
        fail("names already taken:" + clashes);
}

// Generated models may give a parent, a list of children or both.
void completeLinks(Vector<Node>& nodes)
{
    auto listed = Vector<std::uint8_t> {};
    listed.resize(nodes.size(), 0);

    for (int i = 0; i < nodes.size(); ++i)
    {
        for (auto child: nodes[i].children)
        {
            if (child < 0 || child >= nodes.size())
                fail("node '" + nodes[i].name + "' has a child out of range");

            auto& parent = nodes[child].parent;

            if (listed[child] != 0 || (parent != -1 && parent != i))
                fail("node '" + nodes[child].name + "' has two parents");

            parent = i;
            listed[child] = 1;
        }
    }

    for (int i = 0; i < nodes.size(); ++i)
    {
        auto parent = nodes[i].parent;

        if (parent >= nodes.size())
            fail("node '" + nodes[i].name + "' has a parent out of range");

        if (parent >= 0 && listed[i] == 0)
            nodes[parent].children.add(i);
    }
}

// The renderer draws bare meshes only for a model without any nodes.
void giveBareMeshesNodes(Model& part)
{
    if (!part.nodes.empty())
        return;

    part.scenes.clear();

    for (int i = 0; i < part.meshes.size(); ++i)
    {
        auto node = Node {};
        node.name = part.meshes[i].name;
        node.meshIndex = i;
        part.nodes.add(std::move(node));
    }
}

Vector<int> rootsOf(const Model& part)
{
    auto roots = sceneRoots(part);

    for (auto root: roots)
        if (root >= 0 && root < part.nodes.size() && part.nodes[root].parent != -1)
            fail("scene root '" + part.nodes[root].name + "' has a parent");

    return roots;
}

template <typename Visitor>
void visitTextureSlots(Material& material, Visitor&& visit)
{
    visit(material.baseColourTexture);
    visit(material.metallicRoughnessTexture);
    visit(material.normalTexture);
    visit(material.occlusionTexture);
    visit(material.emissiveTexture);

    if (material.specular)
    {
        visit(material.specular->texture);
        visit(material.specular->colourTexture);
    }

    if (material.clearcoat)
    {
        visit(material.clearcoat->texture);
        visit(material.clearcoat->roughnessTexture);
        visit(material.clearcoat->normalTexture);
    }

    if (material.transmission)
        visit(material.transmission->texture);

    if (material.volume)
        visit(material.volume->thicknessTexture);

    if (material.sheen)
    {
        visit(material.sheen->colourTexture);
        visit(material.sheen->roughnessTexture);
    }

    if (material.anisotropy)
        visit(material.anisotropy->texture);

    if (material.iridescence)
    {
        visit(material.iridescence->texture);
        visit(material.iridescence->thicknessTexture);
    }

    if (material.diffuseTransmission)
    {
        visit(material.diffuseTransmission->texture);
        visit(material.diffuseTransmission->colourTexture);
    }

    if (material.height)
        visit(material.height->texture);
}

void remapPart(Model& part, const Placements& to)
{
    for (auto& mesh: part.meshes)
        for (auto& primitive: mesh.primitives)
            to.materials.remap(primitive.materialIndex);

    for (auto& material: part.materials)
        visitTextureSlots(material,
                          [&](TextureSlot& slot)
                          { to.textures.remap(slot.textureIndex); });

    for (auto& texture: part.textures)
    {
        to.images.remap(texture.imageIndex);
        to.samplers.remap(texture.samplerIndex);
    }

    for (auto& node: part.nodes)
    {
        to.nodes.remap(node.parent);
        to.nodes.remap(node.children);
        to.meshes.remap(node.meshIndex);
        to.skins.remap(node.skinIndex);
        to.cameras.remap(node.cameraIndex);
        to.lights.remap(node.lightIndex);
    }

    for (auto& skin: part.skins)
    {
        to.nodes.remap(skin.joints);
        to.nodes.remap(skin.skeletonRoot);
    }

    for (auto& animation: part.animations)
        for (auto& channel: animation.channels)
            to.nodes.remap(channel.nodeIndex);

    for (auto& chain: part.levelOfDetailChains)
    {
        to.nodes.remap(chain.nodeIndex);

        for (auto& level: chain.levels)
        {
            to.nodes.remap(level.nodeIndex);
            to.meshes.remap(level.meshIndex);
        }
    }

    for (auto& volume: part.collisionVolumes)
        to.nodes.remap(volume.nodeIndex);
}

template <typename Item>
void moveAll(Vector<Item>& target, Vector<Item>& part)
{
    target.reserve(target.size() + part.size());

    for (auto& item: part)
        target.add(std::move(item));
}
} // namespace

void mergeInto(Model& target, Model part)
{
    giveBareMeshesNodes(part);
    refuseClashes(target, part);
    completeLinks(part.nodes);

    auto roots = rootsOf(part);
    auto to = Placements {target, part};
    to.nodes.remap(roots);
    remapPart(part, to);

    if (target.scenes.empty())
        target.scenes.add(Scene {});

    target.defaultScene = 0;
    moveAll(target.scenes[0].roots, roots);
    moveAll(target.meshes, part.meshes);
    moveAll(target.materials, part.materials);
    moveAll(target.textures, part.textures);
    moveAll(target.images, part.images);
    moveAll(target.samplers, part.samplers);
    moveAll(target.nodes, part.nodes);
    moveAll(target.skins, part.skins);
    moveAll(target.animations, part.animations);
    moveAll(target.cameras, part.cameras);
    moveAll(target.lights, part.lights);
    moveAll(target.levelOfDetailChains, part.levelOfDetailChains);
    moveAll(target.collisionVolumes, part.collisionVolumes);
    moveAll(target.warnings, part.warnings);
}
} // namespace Litho::Render
