#include <litho_Kit/Kit.h>

#include <NanoTest/NanoTest.h>

using namespace nano;
using namespace Litho::Kit;

namespace
{
// One of everything, every index 0 or 1.
Model makePart()
{
    auto model = Model {};
    model.samplers.add(EACPModels::Sampler {});
    auto image = addImage(model, {.name = "image"});
    auto texture = addTexture(model, image, 0);

    auto material = Material {.name = "material"};
    setTextures(material, texture, texture, texture);
    material.emissiveTexture.textureIndex = texture;
    material.clearcoat = EACPModels::ClearcoatLayer {};
    material.clearcoat->normalTexture.textureIndex = texture;
    auto materialIndex = addMaterial(model, material);

    auto root = addNode(model, "part.root");
    auto child =
        addObject(model, "part.child", makeRoundedBox(), materialIndex, {}, root);
    model.nodes[child].skinIndex = 0;
    model.nodes[child].instances = {{.translation = {1, 2, 3}}};
    model.skins.add({.joints = {root, child}, .skeletonRoot = root});
    model.lights.add(EACPModels::Light {});
    model.nodes[root].lightIndex = 0;
    model.animations.add({.channels = {{.samplerIndex = 0, .nodeIndex = child}}});
    model.scenes.add({.roots = {root}});
    model.defaultScene = 0;
    return model;
}
} // namespace

auto tAppend = test("Model/appendRemapsEveryIndex") = []
{
    auto whole = makePart();
    // Qualified: EACPModels has an appendModel(Model&, Model) of its own.
    auto offsets = Litho::Kit::appendModel(whole, makePart());

    check(offsets.nodes == 2 && offsets.meshes == 1 && offsets.materials == 1);
    check(whole.nodes.size() == 4 && whole.images.size() == 2);

    auto& root = whole.nodes[2];
    auto& child = whole.nodes[3];
    check(root.parent == -1 && root.children == Vector<int> {3});
    check(root.lightIndex == 1 && root.meshIndex == -1);
    check(child.parent == 2 && child.meshIndex == 1 && child.skinIndex == 1);
    check(child.instances.size() == 1 && child.instances[0].translation.z == 3.f);

    check(whole.meshes[1].primitives[0].materialIndex == 1);
    check(whole.textures[1].imageIndex == 1 && whole.textures[1].samplerIndex == 1);
    check(whole.skins[1].joints == Vector<int> {2, 3});
    check(whole.skins[1].skeletonRoot == 2);
    check(whole.animations[1].channels[0].nodeIndex == 3);
    check(whole.animations[1].channels[0].samplerIndex == 0);

    auto& material = whole.materials[1];
    check(material.baseColourTexture.textureIndex == 1);
    check(material.normalTexture.textureIndex == 1);
    check(material.metallicRoughnessTexture.textureIndex == 1);
    check(material.occlusionTexture.textureIndex == 1);
    check(material.emissiveTexture.textureIndex == 1);
    check(material.clearcoat->normalTexture.textureIndex == 1);
    check(material.clearcoat->texture.textureIndex == -1);

    check(whole.scenes.size() == 1 && whole.scenes[0].roots == Vector<int> {0, 2});
};

auto tParent = test("Model/appendUnderANode") = []
{
    auto whole = Model {};
    auto holder = addNode(whole, "holder", {.translation = {5, 0, 0}});
    appendModel(whole, makePart(), holder);

    check(whole.nodes[1].parent == holder);
    check(whole.nodes[holder].children == Vector<int> {1});
    check(whole.bounds.minimum.x > 4.f);
};

auto tFind = test("Model/findByName") = []
{
    auto model = makePart();
    check(findNode(model, "part.child") == 1 && findNode(model, "none") == -1);
    check(findNodesWithPrefix(model, "part.").size() == 2);
    check(findMaterial(model, "material") == 0 && findMaterial(model, "none") == -1);
};
