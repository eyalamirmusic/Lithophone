#include <litho_Core/Random.h>
#include <litho_Core/Terrain.h>
#include <litho_Kit/Kit.h>
#include <litho_Stones/Stones.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

using namespace nano;
using namespace Litho;

namespace
{
const Stones::Content& content()
{
    static auto built = []
    {
        auto start = std::chrono::steady_clock::now();
        auto result = Stones::build({});
        auto took =
            std::chrono::duration<float>(std::chrono::steady_clock::now() - start);
        std::printf("Stones::build: %.2f s\n", (double) took.count());
        return result;
    }();
    return built;
}

std::string numbered(const std::string& name, int index)
{
    return name + "." + std::to_string(index);
}

const Kit::Node& nodeOf(const std::string& name)
{
    auto& model = content().model;
    return model.nodes[Kit::findNode(model, name)];
}

const Kit::Mesh& meshOf(const std::string& name)
{
    return content().model.meshes[nodeOf(name).meshIndex];
}

int trianglesOf(const std::string& name)
{
    auto count = 0;

    for (auto& primitive: meshOf(name).primitives)
        count += primitive.indices.size() / 3;

    return count;
}

const std::string& materialOf(const Kit::Primitive& primitive)
{
    return content().model.materials[primitive.materialIndex].name;
}

float flatLength(const Vec3& v)
{
    return std::sqrt(v.x * v.x + v.z * v.z);
}

// How far the mesh reaches past the hull, over many directions.
float outside(const Kit::Mesh& mesh,
              const std::vector<Vec3>& hull,
              const std::string& only = {})
{
    auto random = Random(5);
    auto worst = -1.f;

    for (auto i = 0; i < 100; ++i)
    {
        auto toward = random.onSphere();
        auto ofMesh = -100.f;
        auto ofHull = -100.f;

        for (auto& primitive: mesh.primitives)
            if (only.empty() || materialOf(primitive) == only)
                for (auto& vertex: primitive.vertices)
                    ofMesh = std::max(ofMesh, dot(vertex.position, toward));

        for (auto& point: hull)
            ofHull = std::max(ofHull, dot(point, toward));

        worst = std::max(worst, ofMesh - ofHull);
    }

    return worst;
}

struct RayHit
{
    float distance = 1.e9f;
    Vec3 normal;
    std::string material;
};

RayHit cast(const std::string& name, const Vec3& from, const Vec3& toward)
{
    auto& node = nodeOf(name);
    auto back = node.local.rotation;
    back.x = -back.x;
    back.y = -back.y;
    back.z = -back.z;
    auto origin = back * (from - node.local.translation);
    auto direction = back * toward;
    auto best = RayHit {};

    for (auto& primitive: meshOf(name).primitives)
    {
        for (auto i = 0; i < primitive.indices.size(); i += 3)
        {
            auto corner = [&](int k)
            { return primitive.vertices[(int) primitive.indices[i + k]].position; };
            auto a = corner(0);
            auto ab = corner(1) - a;
            auto ac = corner(2) - a;
            auto p = cross(direction, ac);
            auto scale = dot(ab, p);

            if (std::abs(scale) < 1.e-12f)
                continue;

            auto offset = origin - a;
            auto u = dot(offset, p) / scale;
            auto q = cross(offset, ab);
            auto v = dot(direction, q) / scale;
            auto t = dot(ac, q) / scale;

            if (u < 0.f || v < 0.f || u + v > 1.f || t <= 0.f || t >= best.distance)
                continue;

            best = {t,
                    node.local.rotation * normalize(cross(ab, ac)),
                    materialOf(primitive)};
        }
    }

    return best;
}
} // namespace

auto tStonesLayout = test("Stones/descriptorsMatchTheLayout") = []
{
    for (auto& info: stones())
    {
        auto& desc = content().stones[(std::size_t) info.index];
        check(desc.index == info.index);
        check(distance(desc.basePosition, info.position) < 1.e-4f);
        check(std::abs(desc.height - info.height) < 1.e-4f);

        auto front = Vec3 {std::sin(desc.yaw), 0.f, std::cos(desc.yaw)};
        auto toPool = Vec3 {-info.position.x, 0.f, -info.position.z};
        check(dot(front, normalize(toPool)) > 0.999f);

        auto top = 0.f;

        for (auto& primitive: meshOf(numbered("stone", info.index)).primitives)
            top = std::max(top, primitive.bounds.maximum.y);

        check(std::abs(top - info.height) < 0.02f);
        check(desc.collisionRadius > 0.4f && desc.collisionRadius < 1.f);
    }

    auto& desc = content().heart;
    check(std::abs(desc.height - Layout::heartHeight) < 1.e-4f);
    check(distance(desc.basePosition, heart().position) < 1.e-4f);
    check(desc.crownPosition.y > desc.basePosition.y + 4.2f);

    auto top = 0.f;

    for (auto& primitive: meshOf("heart").primitives)
        top = std::max(top, primitive.bounds.maximum.y);

    check(std::abs(top - Layout::heartHeight) < 0.03f);
};

auto tStonesStrike = test("Stones/strikePointsLieOnTheBoss") = []
{
    for (auto& desc: content().stones)
    {
        auto hit = cast(numbered("stone", desc.index),
                        desc.strikePoint + desc.strikeNormal * 0.5f,
                        desc.strikeNormal * -1.f);
        check(hit.material == "stone.boss");
        check(std::abs(hit.distance - 0.5f) < 0.015f);
        check(dot(hit.normal, desc.strikeNormal) > 0.97f);
        std::printf("strike.%d %s at %f, facing %f\n",
                    desc.index,
                    hit.material.c_str(),
                    (double) hit.distance,
                    (double) dot(hit.normal, desc.strikeNormal));

        auto height = desc.strikePoint.y - desc.basePosition.y;
        check(height > 0.65f && height < 0.95f);
        check(flatLength(desc.strikePoint - desc.basePosition) < 0.6f);
        check(dot(desc.strikeNormal, desc.basePosition) < 0.f);

        auto glyph = cast(numbered("stone", desc.index),
                          desc.glyphCentre + desc.strikeNormal * 0.5f,
                          desc.strikeNormal * -1.f);
        check(std::abs(glyph.distance - 0.5f) < 0.05f);
    }
};

auto tStonesNames = test("Stones/namesExist") = []
{
    auto& model = content().model;

    for (auto i = 0; i < Layout::stoneCount; ++i)
    {
        check(Kit::findNode(model, numbered("stone", i)) >= 0);
        check(Kit::findNode(model, numbered("flagstones", i)) >= 0);
        check(Kit::findMaterial(model, numbered("glyph", i)) >= 0);

        // The same material lights the symbol and the ring on the ground.
        for (auto name: {"stone", "flagstones"})
        {
            auto& parts = meshOf(numbered(name, i)).primitives;
            check(std::any_of(parts.begin(),
                              parts.end(),
                              [&](auto& part)
                              { return materialOf(part) == numbered("glyph", i); }));
        }
    }

    check(Kit::findNode(model, "heart") >= 0);

    for (auto name: {"stone.body",
                     "stone.boss",
                     "flagstone",
                     "glyph.heart",
                     "heart.body",
                     "heart.crown",
                     "rock.loose"})
        check(Kit::findMaterial(model, name) >= 0);

    for (auto& rock: content().rocks)
        check(Kit::findNode(model, rock.node) >= 0);
};

auto tStonesPads = test("Stones/padTopsStayCloseToTheGround") = []
{
    for (auto& desc: content().stones)
    {
        auto name = numbered("flagstones", desc.index);
        auto& node = nodeOf(name);

        for (auto& primitive: meshOf(name).primitives)
        {
            for (auto& vertex: primitive.vertices)
            {
                check(flatLength(vertex.position) < Layout::padRadius + 0.05f);

                auto place = node.local.translation + node.local.rotation * vertex.position;
                auto above = place.y - groundHeight(place.x, place.z);
                check(above < 0.0205f);
            }
        }

        // Wherever a foot lands inside, something lies between 0 and 2 cm up.
        auto random = Random(9, (std::uint64_t) desc.index);

        for (auto i = 0; i < 60; ++i)
        {
            auto offset = random.inDisc(1.95f);
            auto x = desc.basePosition.x + offset.x;
            auto z = desc.basePosition.z + offset.y;
            auto ground = groundHeight(x, z);
            auto hit = cast(name, {x, ground + 1.f, z}, {0, -1, 0});
            auto above = 1.f - hit.distance;

            if (length(offset) > 0.45f)
                check(above > -0.001f && above < 0.0205f);
        }
    }
};

auto tStonesRocks = test("Stones/rocksRestClearOfEverything") = []
{
    auto& rocks = content().rocks;
    check((int) rocks.size()
          == Layout::stoneCount * Layout::looseRocksPerStone
                 + Layout::looseRocksOnShore);

    for (auto& rock: rocks)
    {
        auto& node = nodeOf(rock.node);
        check(distance(node.local.translation, rock.position) < 1.e-5f);
        check(distance(node.local.scale, {1.f, 1.f, 1.f}) < 1.e-5f);
        check(waterDepth(rock.position.x, rock.position.z) < 0.f);
        check(rock.radius > 0.05f && rock.radius < 0.3f);
        check(flatLength(rock.position) < Layout::playableRadius);

        auto lowest = 10.f;

        for (auto& primitive: meshOf(rock.node).primitives)
        {
            check(primitive.indices.size() / 3 <= 600);

            for (auto& vertex: primitive.vertices)
            {
                auto place = rock.position + rock.rotation * vertex.position;
                lowest = std::min(lowest, place.y - groundHeight(place.x, place.z));
            }
        }

        check(std::abs(lowest) < 0.005f);
        check(outside(meshOf(rock.node), rock.hullPoints) < 0.004f);

        for (auto& stone: content().stones)
        {
            auto offset = rock.position - stone.basePosition;
            check(flatLength(offset) > Layout::padRadius);

            // Pip's way from the pool to the boss.
            auto along = normalize(stone.basePosition);
            auto across = flatLength(cross(Vec3 {along.x, 0.f, along.z}, {0, 1, 0})
                                     * dot(rock.position, Vec3 {-along.z, 0.f, along.x}));
            auto ahead = dot(offset, along) < 0.f && dot(rock.position, along) > 5.f;
            check(!ahead || across > 1.4f);
        }
    }
};

auto tStonesHulls = test("Stones/hullsHoldTheirMeshes") = []
{
    for (auto& desc: content().stones)
    {
        auto past = outside(meshOf(numbered("stone", desc.index)), desc.hullPoints);
        std::printf("hull.%d %f\n", desc.index, (double) past);
        check(past < 0.02f && desc.hullPoints.size() < 200);
    }

    // The plinth is not part of it.
    for (auto part: {"heart.body", "heart.crown"})
    {
        auto past = outside(meshOf("heart"), content().heart.hullPoints, part);
        std::printf("hull.%s %f\n", part, (double) past);
        check(past < 0.03f);
    }
};

auto tStonesBudget = test("Stones/budgets") = []
{
    for (auto i = 0; i < Layout::stoneCount; ++i)
    {
        auto stone = trianglesOf(numbered("stone", i));
        auto pad = trianglesOf(numbered("flagstones", i));
        std::printf("stone.%d %d triangles, flagstones %d\n", i, stone, pad);
        check(stone < 27000);
        check(pad <= 6000);
    }

    std::printf("heart %d triangles\n", trianglesOf("heart"));
    check(trianglesOf("heart") <= 40000);

    auto& model = content().model;
    std::printf("%d images, %d materials\n",
                (int) model.images.size(),
                (int) model.materials.size());

    for (auto& mesh: model.meshes)
    {
        for (auto& primitive: mesh.primitives)
        {
            auto report = Kit::inspect(primitive);
            auto sound = report.indicesValid && report.badNormals == 0
                         && report.badTangents == 0
                         && report.degenerateTriangles < 20;

            if (!sound)
                std::printf("%s / %s: valid %d, degenerate %d, normals %d, "
                            "tangents %d\n",
                            mesh.name.c_str(),
                            materialOf(primitive).c_str(),
                            (int) report.indicesValid,
                            report.degenerateTriangles,
                            report.badNormals,
                            report.badTangents);

            check(sound);
        }
    }
};

auto tStonesRepeat = test("Stones/sameSeedSameStones") = []
{
    auto& first = content();
    auto second = Stones::build({});
    auto same = first.model.meshes.size() == second.model.meshes.size();

    for (auto i = 0; same && i < first.model.meshes.size(); ++i)
    {
        auto& a = first.model.meshes[i].primitives;
        auto& b = second.model.meshes[i].primitives;
        same = a.size() == b.size();

        for (auto k = 0; same && k < a.size(); ++k)
        {
            same = a[k].vertices.size() == b[k].vertices.size()
                   && a[k].indices == b[k].indices;

            for (auto v = 0; same && v < a[k].vertices.size(); ++v)
                same = a[k].vertices[v].position == b[k].vertices[v].position;
        }
    }

    check(same);

    for (auto i = 0; same && i < first.model.images.size(); ++i)
        same = first.model.images[i].rgba == second.model.images[i].rgba;

    check(same);

    auto other = Stones::build({.seed = 2});
    check(distance(other.rocks[0].position, first.rocks[0].position) > 0.001f);
};
