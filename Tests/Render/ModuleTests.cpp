#include <litho_Render/ModelMerging.h>
#include <litho_Render/Scene.h>
#include <litho_Render/SkyTransition.h>
#include <litho_Render/ViewInfo.h>

#include <EACPModels/Scene/SceneBuilding.h>
#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

using namespace nano;
using namespace EACPModels;
using Litho::Render::NodeHierarchy;

namespace
{
// A primitive, material, texture, image and sampler each, a skinned node with
// one joint under it, and an instanced child.
Model makePart(const std::string& prefix, bool withParents = true)
{
    auto model = Model {};
    model.images.add(ImageData {.name = prefix + ".image"});
    model.samplers.add(Sampler {});
    model.textures.add(TextureRef {.imageIndex = 0, .samplerIndex = 0});

    auto material = Material {};
    material.name = prefix + ".material";
    material.normalTexture.textureIndex = 0;
    material.clearcoat.emplace().roughnessTexture.textureIndex = 0;
    material.height.emplace().texture.textureIndex = 0;
    model.materials.add(material);

    auto primitive = Primitive {};
    primitive.materialIndex = 0;
    auto mesh = Mesh {};
    mesh.name = prefix + ".mesh";
    mesh.primitives.add(primitive);
    model.meshes.add(mesh);

    auto root = Node {};
    root.name = prefix + ".root";
    root.meshIndex = 0;
    root.skinIndex = 0;
    root.children.add(1);
    root.local.translation = {1.f, 0.f, 0.f};
    model.nodes.add(root);

    auto joint = Node {};
    joint.name = prefix + ".joint";
    joint.parent = withParents ? 0 : -1;
    joint.instances.add(TRS {});
    joint.local.translation = {0.f, 2.f, 0.f};
    model.nodes.add(joint);

    auto skin = Skin {};
    skin.joints.add(1);
    skin.inverseBindMatrices.add(Mat4::translation({0.f, -2.f, 0.f}));
    skin.skeletonRoot = 1;
    model.skins.add(skin);
    return model;
}

Node makeNode(int parent, const Vec3& offset)
{
    auto node = Node {};
    node.parent = parent;
    node.local.translation = offset;
    return node;
}

// 0 > 1 > 2 and 0 > 3, with 4 on its own.
NodeHierarchy makeHierarchy()
{
    auto nodes = Vector<Node> {};
    nodes.add(makeNode(-1, {1.f, 0.f, 0.f}));
    nodes.add(makeNode(0, {0.f, 1.f, 0.f}));
    nodes.add(makeNode(1, {0.f, 0.f, 1.f}));
    nodes.add(makeNode(0, {5.f, 0.f, 0.f}));
    nodes.add(makeNode(-1, {9.f, 0.f, 0.f}));
    nodes[0].children.add(1);
    nodes[0].children.add(3);
    nodes[1].children.add(2);
    return NodeHierarchy {nodes};
}

Vec3 originOf(const Mat4& world)
{
    return {world.at(3, 0), world.at(3, 1), world.at(3, 2)};
}

bool isNear(const Vec3& a, const Vec3& b)
{
    return length(a - b) < 1e-4f;
}

template <typename Action>
std::string failureOf(Action&& action)
{
    try
    {
        action();
    }
    catch (const std::runtime_error& error)
    {
        return error.what();
    }

    return {};
}
} // namespace

auto tMergeRemaps = test("Render/mergingRemapsEveryIndex") = []
{
    auto merged = Model {};
    Litho::Render::mergeInto(merged, makePart("a"));
    Litho::Render::mergeInto(merged, makePart("b"));

    check(merged.nodes.size() == 4);
    check(merged.scenes.size() == 1 && merged.defaultScene == 0);
    check(merged.scenes[0].roots.size() == 2 && merged.scenes[0].roots[1] == 2);

    check(merged.meshes[1].primitives[0].materialIndex == 1);
    check(merged.materials[1].normalTexture.textureIndex == 1);
    check(merged.materials[1].clearcoat->roughnessTexture.textureIndex == 1);
    check(merged.materials[1].height->texture.textureIndex == 1);
    check(merged.materials[1].baseColourTexture.textureIndex == -1);
    check(merged.materials[1].clearcoat->texture.textureIndex == -1);
    check(merged.textures[1].imageIndex == 1 && merged.textures[1].samplerIndex == 1);
    check(merged.images[1].name == "b.image");

    const auto& root = merged.nodes[2];
    check(root.parent == -1 && root.children[0] == 3);
    check(root.meshIndex == 1 && root.skinIndex == 1 && root.lightIndex == -1);
    check(merged.nodes[3].parent == 2);
    check(merged.nodes[3].instances.size() == 1);
    check(merged.skins[1].joints[0] == 3 && merged.skins[1].skeletonRoot == 3);

    check(merged.nodes[0].children[0] == 1 && merged.skins[0].joints[0] == 1);
};

auto tMergeCompletesLinks = test("Render/mergingCompletesOneSidedLinks") = []
{
    auto merged = Model {};
    Litho::Render::mergeInto(merged, makePart("a"));
    Litho::Render::mergeInto(merged, makePart("b", false));
    check(merged.nodes[3].parent == 2);
    check(merged.scenes[0].roots.size() == 2);
};

auto tMergeBareMeshes = test("Render/bareMeshesGetNodes") = []
{
    auto bare = Model {};
    bare.meshes.add(Mesh {.name = "bare"});

    auto merged = Model {};
    Litho::Render::mergeInto(merged, makePart("a"));
    Litho::Render::mergeInto(merged, bare);
    check(findNode(merged, "bare") == 2 && merged.nodes[2].meshIndex == 1);
    check(merged.scenes[0].roots[1] == 2);
};

auto tMergeClash = test("Render/mergingRefusesTakenNames") = []
{
    auto merged = Model {};
    Litho::Render::mergeInto(merged, makePart("a"));
    auto clash =
        failureOf([&] { Litho::Render::mergeInto(merged, makePart("a")); });

    check(clash.find("a.root") != std::string::npos);
    check(clash.find("a.material") != std::string::npos);
    check(merged.nodes.size() == 2 && merged.materials.size() == 1);

    auto twice = makePart("b");
    twice.nodes[1].name = "b.root";
    check(!failureOf([&] { Litho::Render::mergeInto(merged, twice); }).empty());
};

auto tMergeRange = test("Render/mergingRefusesStrayIndices") = []
{
    auto stray = makePart("a");
    stray.meshes[0].primitives[0].materialIndex = 1;
    auto merged = Model {};
    check(!failureOf([&] { Litho::Render::mergeInto(merged, stray); }).empty());
    check(merged.nodes.empty() && merged.scenes.empty());
};

auto tLookup = test("Render/sceneFindsNames") = []
{
    auto part = Model {};

    for (auto name: {"rock.10", "rock.2", "rock.1", "stone.0"})
    {
        auto node = Node {};
        node.name = name;
        part.nodes.add(node);
    }

    auto scene = Litho::Render::Scene {};
    scene.add(makePart("a"));
    scene.add(part);
    scene.prepare();

    check(scene.node("stone.0").index == 5);
    check(scene.material("a.material").index == 0);
    check(!scene.node("nothing").isValid() && !scene.node("").isValid());
    check(!scene.material("nothing").isValid());

    auto rocks = scene.nodesWithPrefix("rock.");
    check(rocks.size() == 3);
    check(rocks[0].index == 4 && rocks[1].index == 3 && rocks[2].index == 2);

    scene.setLocal(scene.node("nothing"), {});
    scene.setWorld({99}, {});
    scene.setEmissive({}, {1.f, 1.f, 1.f});
    check(scene.commit() == 0);
    check(!failureOf([&] { scene.add(makePart("b")); }).empty());
};

auto tLocalChain = test("Render/localChainsPropagate") = []
{
    auto hierarchy = makeHierarchy();
    check(isNear(originOf(hierarchy.getWorld(2)), {1.f, 1.f, 1.f}));

    auto quarterTurn = TRS {};
    quarterTurn.rotation =
        Quat::fromAxisAngle({0.f, 1.f, 0.f}, std::acos(-1.f) * 0.5f);
    hierarchy.setLocal(1, quarterTurn);
    check(hierarchy.update() == 2);
    check(isNear(originOf(hierarchy.getWorld(2)), {2.f, 0.f, 0.f}));
};

auto tWorldOverride = test("Render/worldOverridesHoldAndCarryChildren") = []
{
    auto hierarchy = makeHierarchy();
    hierarchy.setWorld(1, Mat4::translation({0.f, 10.f, 0.f}));
    check(hierarchy.update() == 2);
    check(isNear(originOf(hierarchy.getWorld(2)), {0.f, 10.f, 1.f}));

    auto moved = TRS {};
    moved.translation = {100.f, 0.f, 0.f};
    hierarchy.setLocal(0, moved);
    hierarchy.update();
    check(isNear(originOf(hierarchy.getWorld(1)), {0.f, 10.f, 0.f}));
    check(isNear(originOf(hierarchy.getWorld(3)), {105.f, 0.f, 0.f}));

    hierarchy.setLocal(1, hierarchy.getLocal(1));
    hierarchy.update();
    check(isNear(originOf(hierarchy.getWorld(2)), {100.f, 1.f, 1.f}));
};

auto tDirtySubtrees = test("Render/onlyChangedSubtreesAreWalked") = []
{
    auto hierarchy = makeHierarchy();
    check(hierarchy.update() == 0);

    hierarchy.setLocal(4, hierarchy.getLocal(4));
    check(hierarchy.update() == 0);

    auto lifted = TRS {};
    lifted.translation = {0.f, 3.f, 0.f};
    hierarchy.setLocal(3, lifted);
    check(hierarchy.update() == 1);
    check(hierarchy.hasMoved(3) && !hierarchy.hasMoved(1) && !hierarchy.hasMoved(0));

    // The nested change is walked once, as part of its ancestor's subtree.
    hierarchy.setLocal(2, lifted);
    hierarchy.setLocal(0, lifted);
    check(hierarchy.update() == 4);
    check(hierarchy.hasMoved(2) && !hierarchy.hasMoved(4));
    check(isNear(originOf(hierarchy.getWorld(2)), {0.f, 7.f, 0.f}));
    check(hierarchy.update() == 0);
};

auto tCycle = test("Render/cyclesAreRefused") = []
{
    auto nodes = Vector<Node> {};
    nodes.add(makeNode(1, {}));
    nodes.add(makeNode(0, {}));
    nodes[0].children.add(1);
    nodes[1].children.add(0);
    check(!failureOf([&] { NodeHierarchy {nodes}; }).empty());
};

auto tPalettes = test("Render/palettesFollowTheirJoints") = []
{
    auto scene = Litho::Render::Scene {};
    scene.add(makePart("a"));
    scene.add(makePart("b"));
    scene.prepare();

    auto palette = [&] { return scene.deformation().skinPalette(2); };
    check(scene.deformation().nodeWorldMatrices.size() == 4);
    check(palette().size() == 1);
    check(isNear(originOf(palette()[0]), {}));

    auto raised = TRS {};
    raised.translation = {0.f, 2.5f, 0.f};
    scene.setLocal(scene.node("b.joint"), raised);
    check(scene.commit() == 1);
    check(isNear(originOf(palette()[0]), {0.f, 0.5f, 0.f}));
    check(isNear(originOf(scene.deformation().skinPalette(0)[0]), {}));

    // Moving the mesh and its joint together bends nothing.
    scene.setWorld(scene.node("b.root"), Mat4::translation({7.f, 7.f, 7.f}));
    scene.commit();
    check(isNear(originOf(palette()[0]), {0.f, 0.5f, 0.f}));
    check(isNear(originOf(scene.deformation().nodeWorldMatrices[3]),
                 {7.f, 9.5f, 7.f}));
};

auto tViewInfo = test("Render/viewInfoInvertsTheProjection") = []
{
    auto camera = SceneCamera {};
    camera.eye = {3.f, 2.f, 5.f};
    camera.view = Mat4::lookAt(camera.eye, {}, {0.f, 1.f, 0.f});
    camera.nearPlane = 0.1f;
    camera.farPlane = 200.f;

    auto info = Litho::Render::ViewInfo::from(camera, 1600, 900);
    check(info.viewProjection == camera.viewProjection(1600.f / 900.f));

    auto point = Vec4 {0.4f, -0.2f, 0.3f, 1.f};
    auto clip = info.viewProjection * point;
    auto back = info.inverseViewProjection * (clip * (1.f / clip.w));
    check(isNear(Vec3 {back.x, back.y, back.z} * (1.f / back.w),
                 {point.x, point.y, point.z}));
};

auto tSkyTransition = test("Render/skyMovesEvenlyToItsTarget") = []
{
    constexpr auto step = 1.f / 60.f;
    auto night = Blocks::AtmosphereSettings {};
    night.towardSun = {1.f, -0.1f, 0.f};
    auto day = night;
    day.towardSun = {1.f, 0.1f, 0.f};

    auto sky = Litho::Render::SkyTransition {};
    sky.jumpTo(night);
    check(sky.isSettled() && !sky.advance(step));

    sky.setTarget(day);
    auto frames = 0;
    auto last = sky.getShown().getTowardSun().y;
    auto largestStep = 0.f;

    while (!sky.isSettled() && frames < 1000)
    {
        sky.advance(step);
        auto height = sky.getShown().getTowardSun().y;
        check(height >= last - 1e-5f);
        largestStep = std::max(largestStep, height - last);
        last = height;
        ++frames;
    }

    check(frames > 30 && frames < 200);
    check(largestStep < 0.01f);
    check(sky.getShown().getSettings() == day);
};

auto tSkyDrift = test("Render/skyKeepsUpWithADriftingTarget") = []
{
    constexpr auto step = 1.f / 60.f;
    auto settings = Blocks::AtmosphereSettings {};
    settings.towardSun = {1.f, 0.f, 0.f};
    auto sky = Litho::Render::SkyTransition {};
    sky.jumpTo(settings);

    auto still = 0;

    for (int frame = 0; frame < 120; ++frame)
    {
        settings.towardSun.y += 0.0005f;
        sky.setTarget(settings);
        still += sky.advance(step) || frame < 10 ? 0 : 1;
    }

    check(still == 0);
    check(settings.towardSun.y - sky.getShown().getTowardSun().y < 0.006f);
};
