#include <litho_Anim/RigSpec.h>
#include <litho_Character/Character.h>
#include <litho_Kit/Kit.h>

#include <NanoTest/NanoTest.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>

using namespace nano;
using namespace Litho;
using EACPModels::Model;
using EACPModels::Vec3;

namespace
{
const Model& pip()
{
    static const auto content = []
    {
        auto before = std::chrono::steady_clock::now();
        auto built = Character::build();
        auto spent = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - before);
        std::printf("build: %.0f ms\n", spent.count());
        return built;
    }();
    return content.model;
}

bool near(float a, float b, float slack = 1.e-5f)
{
    return std::abs(a - b) <= slack;
}

bool near(const Vec3& a, const Vec3& b)
{
    return near(a.x, b.x) && near(a.y, b.y) && near(a.z, b.z);
}

int nodeOf(Anim::Joint joint)
{
    return Kit::findNode(pip(), Anim::name(joint));
}

int triangles(const Model& model)
{
    auto count = 0;

    for (auto& mesh: model.meshes)
        for (auto& primitive: mesh.primitives)
            count += primitive.indices.size() / 3;

    return count;
}

// The extent in Pip's space of what hangs on these joints.
EACPModels::Bounds boundsOf(Anim::Joint first, Anim::Joint last)
{
    auto bounds = EACPModels::Bounds {};

    for (auto index = (int) first; index <= (int) last; ++index)
    {
        auto joint = (Anim::Joint) index;
        auto mesh = pip().nodes[nodeOf(joint)].meshIndex;
        auto place = Anim::bindWorld(joint);

        if (mesh < 0)
            continue;

        for (auto& primitive: pip().meshes[mesh].primitives)
            for (auto& vertex: primitive.vertices)
                bounds.include(place.translation + place.rotation * vertex.position);
    }

    return bounds;
}

auto tJoints = test("Character/one node per joint, as the rig says") = []
{
    auto counts = std::map<std::string, int> {};

    for (auto& node: pip().nodes)
        ++counts[node.name];

    for (auto index = 0; index < Anim::jointCount; ++index)
    {
        auto joint = (Anim::Joint) index;
        check(counts[std::string {Anim::name(joint)}] == 1);
        auto& node = pip().nodes[nodeOf(joint)];
        auto above = Anim::parent(joint);
        check(node.parent == (above == Anim::Joint::Count ? -1 : nodeOf(above)));

        auto bound = Anim::bindLocal(joint);
        check(near(node.local.translation, bound.translation));
        check(near(node.local.scale, bound.scale));
        check(near(node.local.rotation * Vec3 {1.f, 2.f, 3.f},
                   bound.rotation * Vec3 {1.f, 2.f, 3.f}));
    }
};

auto tGlow = test("Character/emissive materials are separate and lit") = []
{
    for (auto name: {Character::lanternMaterialName,
                     Character::eyesMaterialName,
                     Character::bulbMaterialName})
    {
        auto index = Kit::findMaterial(pip(), name);
        check(index >= 0);

        if (index < 0)
            continue;

        check(pip().materials[index].emissiveStrength > 0.f);
        check(pip().materials[index].emissiveFactor.x > 0.f);
        auto used = false;

        for (auto& mesh: pip().meshes)
            for (auto& primitive: mesh.primitives)
                used = used || primitive.materialIndex == index;

        check(used);
    }
};

auto tMeshes = test("Character/meshes are sound") = []
{
    for (auto& mesh: pip().meshes)
    {
        for (auto& primitive: mesh.primitives)
        {
            auto report = Kit::inspect(primitive);

            if (!report.sound())
                std::printf("%s, material %d: indices %d degenerate %d normals %d "
                            "tangents %d\n",
                            mesh.name.c_str(),
                            primitive.materialIndex,
                            (int) report.indicesValid,
                            report.degenerateTriangles,
                            report.badNormals,
                            report.badTangents);

            check(report.sound());
            check(primitive.materialIndex >= 0);
            check(primitive.materialIndex < pip().materials.size());
        }
    }
};

auto tScarf = test("Character/the scarf is skinned to its eight joints") = []
{
    auto index = Kit::findNode(pip(), Character::scarfNodeName);
    check(index >= 0);
    check(pip().skins.size() == 1);
    check(pip().nodes[index].skinIndex == 0);

    auto& skin = pip().skins[0];
    check(skin.joints.size() == Anim::scarfCount);
    check(skin.inverseBindMatrices.size() == Anim::scarfCount);

    for (auto joint = 0; joint < Anim::scarfCount; ++joint)
    {
        check(skin.joints[joint] == nodeOf(Anim::scarfJoint(joint)));
        auto pivot = Anim::bindWorld(Anim::scarfJoint(joint)).translation;
        check(length(transformPoint(skin.inverseBindMatrices[joint], pivot)) < 1.e-4f);
    }

    auto used = std::array<bool, Anim::scarfCount> {};
    auto normalised = true;

    for (auto& vertex: pip().meshes[pip().nodes[index].meshIndex].primitives[0].vertices)
    {
        auto& w = vertex.weights;
        normalised = normalised && near(w.x + w.y + w.z + w.w, 1.f, 1.e-4f)
                     && std::min({w.x, w.y, w.z, w.w}) >= 0.f;

        for (auto influence = 0; influence < 4; ++influence)
        {
            normalised = normalised && vertex.joints[influence] < Anim::scarfCount;
            used[vertex.joints[influence]] = true;
        }
    }

    check(normalised);

    for (auto joint: used)
        check(joint);
};

auto tSize = test("Character/stands on the ground at the rig's height") = []
{
    using Anim::Joint;
    auto head = boundsOf(Joint::Head, Joint::Head);
    auto boots = boundsOf(Joint::LegUpperL, Joint::FootR);
    check(near(head.maximum.y, Anim::dimensions.height, 0.02f));
    check(near(boots.minimum.y, 0.f, 0.003f));

    // The visor stays behind the eyes.
    auto eyes = boundsOf(Joint::EyeL, Joint::EyeR);
    std::printf("head top %.3f, eyes z %.4f, head z %.4f\n",
                (double) head.maximum.y,
                (double) eyes.maximum.z,
                (double) head.maximum.z);
    check(eyes.maximum.z > Anim::dimensions.eyeOffset.z);
};

auto tBudget = test("Character/stays within budget") = []
{
    auto pixels = 0;

    for (auto& image: pip().images)
        pixels += image.width * image.height;

    std::printf("triangles %d, primitives of %d meshes, images %d, megapixels %.2f\n",
                triangles(pip()),
                (int) pip().meshes.size(),
                (int) pip().images.size(),
                (double) pixels / 1048576.0);
    check(triangles(pip()) < 80000);
    check(pixels <= 12 * 1024 * 1024);
};

auto tSame = test("Character/builds the same every time") = []
{
    auto settings = Character::Settings {.textureSize = 128};
    auto a = Character::build(settings).model;
    auto b = Character::build(settings).model;
    check(a.meshes.size() == b.meshes.size());
    auto same = true;

    for (auto mesh = 0; mesh < a.meshes.size(); ++mesh)
    {
        for (auto part = 0; part < a.meshes[mesh].primitives.size(); ++part)
        {
            auto& first = a.meshes[mesh].primitives[part];
            auto& second = b.meshes[mesh].primitives[part];
            same = same && first.indices == second.indices
                   && first.vertices.size() == second.vertices.size();

            for (auto i = 0; same && i < first.vertices.size(); ++i)
                same = near(first.vertices[i].position, second.vertices[i].position)
                       && first.vertices[i].colour.x == second.vertices[i].colour.x;
        }
    }

    for (auto image = 0; image < a.images.size(); ++image)
        same = same && a.images[image].rgba == b.images[image].rgba;

    check(same);
};
} // namespace
