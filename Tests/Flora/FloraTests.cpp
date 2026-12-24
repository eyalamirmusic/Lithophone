#include <litho_Core/Layout.h>
#include <litho_Core/Terrain.h>
#include <litho_Flora/Flora.h>
#include <litho_Kit/Kit.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cstdio>
#include <set>
#include <string_view>

using namespace nano;
using namespace Litho;

namespace
{
const Flora::Content& full()
{
    static const auto content = Flora::build({.seed = 1});
    return content;
}

struct Counts
{
    int nodes = 0;
    int instances = 0;
    int triangles = 0;
};

Counts count(const EACPModels::Model& model, std::string_view prefix)
{
    auto counts = Counts {};

    for (auto index: Kit::findNodesWithPrefix(model, prefix))
    {
        auto& node = model.nodes[index];
        auto copies = std::max(node.instances.size(), 1);
        ++counts.nodes;
        counts.instances += copies;

        for (auto& primitive: model.meshes[node.meshIndex].primitives)
            counts.triangles += copies * primitive.indices.size() / 3;
    }

    return counts;
}

template <typename Check>
bool everyPlace(std::string_view prefix, Check&& isRight)
{
    auto& model = full().model;
    auto places = 0;

    for (auto index: Kit::findNodesWithPrefix(model, prefix))
        for (auto& place: model.nodes[index].instances)
        {
            ++places;

            if (!isRight(place.translation))
                return false;
        }

    return places > 0;
}

float laneDistance(const Vec3& place)
{
    auto nearest = 1000.f;

    for (auto& stone: stones())
    {
        auto share = std::clamp((place.x * stone.position.x + place.z * stone.position.z)
                                    / (Layout::stoneRingRadius * Layout::stoneRingRadius),
                                0.3f,
                                1.f);
        nearest = std::min(nearest,
                           std::hypot(place.x - stone.position.x * share,
                                      place.z - stone.position.z * share));
    }

    return nearest;
}

constexpr auto plants = {"grass.", "reeds.", "flower.", "clover.", "fern.", "shroom."};
} // namespace

auto tGrassGrows = test("Flora/grassAndFlowersOnlyWhereTheGroundLetsThem") = []
{
    auto fertile = [](const Vec3& at) { return grassDensity(at.x, at.z) > 0.f; };
    check(everyPlace("grass.", fertile));
    check(everyPlace("flower.", fertile));
    check(everyPlace("clover.", fertile));
};

auto tClear = test("Flora/padsWaterAndLanesStayClear") = []
{
    auto offPadsAndDry = [](const Vec3& at)
    { return flagstoneMask(at.x, at.z) < 0.5f && waterDepth(at.x, at.z) < 0.07f; };

    for (auto* prefix: plants)
        check(everyPlace(prefix, offPadsAndDry));

    check(everyPlace("reeds.", [](const Vec3& at) { return laneDistance(at) > 1.4f; }));
    check(everyPlace("flower.", [](const Vec3& at) { return laneDistance(at) > 1.2f; }));
};

auto tRooted = test("Flora/plantsStandOnTheGround") = []
{
    for (auto* prefix: plants)
        check(everyPlace(prefix,
                         [](const Vec3& at)
                         { return nearlyEqual(at.y, groundHeight(at.x, at.z)); }));
};

auto tBudgets = test("Flora/budgets") = []
{
    auto& model = full().model;
    auto grass = count(model, "grass.");
    check(grass.instances <= 14000);
    check(grass.instances > 9000);
    check(grass.triangles <= 1200000);
    check(grass.nodes <= 320);

    auto accents = 0;

    for (auto* prefix: {"reeds.", "flower.", "clover.", "fern.", "shroom."})
        accents += count(model, prefix).triangles;

    check(accents <= 175000);
    check(count(model, "chimeTree").triangles <= 48000);
};

auto tSway = test("Flora/swayIsNothingAtTheRootAndGrowsToTheTip") = []
{
    auto& model = full().model;

    for (auto& mesh: model.meshes)
    {
        for (auto& primitive: mesh.primitives)
        {
            auto& name = model.materials[primitive.materialIndex].name;

            if (!name.ends_with(".sway") || name == "moss.sway")
                continue;

            auto rooted = true;
            auto most = 0.f;
            auto phases = std::set<float> {};

            for (auto& vertex: primitive.vertices)
            {
                rooted = rooted && (vertex.position.y > 0.f || vertex.uv1.x < 0.02f);
                rooted = rooted && vertex.uv1.x <= 1.f && vertex.uv1.y <= 1.f;
                most = std::max(most, vertex.uv1.x);
                phases.insert(vertex.uv1.y);
            }

            check(rooted);
            check(most > 0.1f);
            check(phases.size() > 4);
        }
    }
};

auto tMeshes = test("Flora/meshesAreSound") = []
{
    for (auto& mesh: full().model.meshes)
        for (auto& primitive: mesh.primitives)
        {
            auto report = Kit::inspect(primitive);
            check(report.sound());

            if (!report.sound())
                std::printf("%s: %d degenerate, %d normals, %d tangents\n",
                            mesh.name.c_str(),
                            report.degenerateTriangles,
                            report.badNormals,
                            report.badTangents);
        }
};

auto tChimes = test("Flora/chimesHangFromTheTreeClearOfTheGround") = []
{
    auto& content = full();
    auto& model = content.model;
    check(content.chimes.size() == (std::size_t) Layout::chimeCount);

    auto treeNode = Kit::findNode(model, "chimeTree");
    check(treeNode >= 0);
    auto& tree = model.nodes[treeNode];
    auto& wood = model.meshes[tree.meshIndex].primitives[0];
    auto lowest = 10.f;

    for (auto i = std::size_t {}; i < content.chimes.size(); ++i)
    {
        auto& chime = content.chimes[i];
        check(chime.node == "chime." + std::to_string(i));

        auto index = Kit::findNode(model, chime.node);
        check(index >= 0);
        auto& node = model.nodes[index];
        check(node.parent < 0);
        check(distance(node.local.translation, chime.anchor) < 1.e-4f);

        auto nearest = 10.f;

        for (auto& vertex: wood.vertices)
            nearest = std::min(
                nearest,
                distance(tree.local.translation + vertex.position, chime.anchor));

        check(nearest < 0.03f);

        auto end = chime.anchor.y - chime.cordLength - chime.tubeLength
                   - groundHeight(chime.anchor.x, chime.anchor.z);
        lowest = std::min(lowest, end);
        check(end > 0.55f);
        check(end < 1.2f);
        check(chime.cordLength >= 0.5f && chime.cordLength <= 0.9f);

        auto& bounds = model.meshes[node.meshIndex].bounds;
        check(std::abs(bounds.minimum.y + chime.cordLength + chime.tubeLength) < 0.002f);

        if (i > 0)
        {
            auto& last = content.chimes[i - 1];
            auto gap = distance(last.anchor, chime.anchor);
            check(gap > 0.055f && gap < 0.085f);
            check(last.tubeLength > chime.tubeLength);
            check(last.pitch < chime.pitch);
        }
    }

    check(lowest < 0.9f);
    check(content.chimes.front().pitch == 0.f);
    check(content.chimes.back().pitch == 1.f);
};

auto tTree = test("Flora/theTreeStandsWhereTheLayoutSaysAtItsHeight") = []
{
    auto& content = full();
    check(distance(content.tree.base, Layout::chimeTreePosition()) < 1.e-4f);

    auto& node = content.model.nodes[Kit::findNode(content.model, "chimeTree")];
    auto top = content.model.meshes[node.meshIndex].bounds.maximum.y;
    check(top > 4.2f && top < 4.9f);
};

auto tNames = test("Flora/materialNames") = []
{
    for (auto* name: {"grass.lush.sway",
                      "grass.dry.sway",
                      "grass.cool.sway",
                      "moss.sway",
                      "shroom.glow",
                      "reed.sway"})
        check(Kit::findMaterial(full().model, name) >= 0);
};

auto tSeeds = test("Flora/oneSeedAlwaysGrowsTheSame") = []
{
    auto placesOf = [](const Flora::Content& content)
    {
        auto places = std::vector<Vec3> {};

        for (auto& node: content.model.nodes)
            for (auto& place: node.instances)
                places.push_back(place.translation);

        return places;
    };

    auto same = [](const std::vector<Vec3>& a, const std::vector<Vec3>& b)
    {
        return std::equal(a.begin(),
                          a.end(),
                          b.begin(),
                          b.end(),
                          [](const Vec3& p, const Vec3& q)
                          { return p.x == q.x && p.y == q.y && p.z == q.z; });
    };

    auto again = Flora::build({.seed = 1});
    auto other = Flora::build({.seed = 2});
    check(same(placesOf(full()), placesOf(again)));
    check(!same(placesOf(full()), placesOf(other)));
};

auto tDensity = test("Flora/densityScalesTheCounts") = []
{
    auto all = count(full().model, "grass.").instances;
    auto half = count(Flora::build({.density = 0.5f}).model, "grass.").instances;
    check(half > all * 2 / 5 && half < all * 3 / 5);

    auto none = Flora::build({.density = 0.f});
    check(count(none.model, "grass.").nodes == 0);
    check(Kit::findNode(none.model, "chimeTree") >= 0);
};
