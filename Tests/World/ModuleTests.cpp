#include <litho_World/World.h>

#include <litho_Core/Layout.h>
#include <litho_Core/Random.h>
#include <litho_Core/Terrain.h>
#include <litho_Kit/Kit.h>

#include <NanoTest/NanoTest.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <set>

using namespace nano;
using namespace Litho;

namespace
{
using Kit::Primitive;

const World::Content& world()
{
    static const auto content = World::build({.detail = 0.3f});
    return content;
}

int drawnTriangles(const EACPModels::Model& model)
{
    auto count = 0;

    for (const auto& node: model.nodes)
        if (node.meshIndex >= 0)
            for (const auto& primitive: model.meshes[node.meshIndex].primitives)
                count += primitive.indices.size() / 3
                         * std::max(1, (int) node.instances.size());

    return count;
}

template <typename Function>
void eachGroundTriangle(Function&& function)
{
    const auto& model = world().model;

    for (const auto& node: model.nodes)
    {
        if (!node.name.starts_with("terrain.") && !node.name.starts_with("cliff.")
            && node.name != "poolBed")
            continue;

        for (const auto& primitive: model.meshes[node.meshIndex].primitives)
            for (auto i = 0; i < primitive.indices.size(); i += 3)
                function(primitive.vertices[(int) primitive.indices[i]],
                         primitive.vertices[(int) primitive.indices[i + 1]],
                         primitive.vertices[(int) primitive.indices[i + 2]]);
    }
}

float turnedArea(const Vec3& a, const Vec3& b, const Vec3& c)
{
    return 0.5f * ((b.z - a.z) * (c.x - a.x) - (b.x - a.x) * (c.z - a.z));
}

std::optional<float>
    heightInside(const Vec3& a, const Vec3& b, const Vec3& c, float x, float z)
{
    auto p = Vec3 {x, 0.f, z};
    auto whole = turnedArea(a, b, c);
    auto u = turnedArea(p, b, c) / whole;
    auto v = turnedArea(a, p, c) / whole;
    auto w = 1.f - u - v;

    if (whole <= 0.f || u < 0.f || v < 0.f || w < 0.f)
        return {};

    return u * a.y + v * b.y + w * c.y;
}

struct Probe
{
    float x = 0.f;
    float z = 0.f;
    int covers = 0;
    float worstError = 0.f;
};

// Layers overlap, but on every triangle of the ground just one is complete.
bool isComplete(const Kit::Vertex& vertex)
{
    return vertex.colour.w > 2.05f;
}
} // namespace

auto tSurface = test("World/surfaceMatchesGround") = []
{
    auto random = Random {7};
    auto probes = std::vector<Probe> {};

    for (auto i = 0; i < 1500; ++i)
    {
        auto place = random.inDisc(23.9f);
        probes.push_back({place.x, place.y});
    }

    std::sort(probes.begin(),
              probes.end(),
              [](const Probe& a, const Probe& b) { return a.x < b.x; });

    eachGroundTriangle(
        [&](const Kit::Vertex& a, const Kit::Vertex& b, const Kit::Vertex& c)
        {
            auto low = std::min({a.position.x, b.position.x, c.position.x});
            auto high = std::max({a.position.x, b.position.x, c.position.x});
            auto probe = std::lower_bound(probes.begin(),
                                          probes.end(),
                                          low,
                                          [](const Probe& p, float x)
                                          { return p.x < x; });

            for (; probe != probes.end() && probe->x <= high; ++probe)
                if (auto height = heightInside(
                        a.position, b.position, c.position, probe->x, probe->z))
                {
                    auto error = std::abs(*height - groundHeight(probe->x, probe->z));
                    probe->worstError = std::max(probe->worstError, error);
                    probe->covers += isComplete(a) && isComplete(b) && isComplete(c);
                }
        });

    auto worst = 0.f;
    auto gaps = 0;
    auto overlaps = 0;

    for (const auto& probe: probes)
    {
        worst = std::max(worst, probe.worstError);
        gaps += probe.covers == 0;
        overlaps += probe.covers > 1;
    }

    check(worst < 0.02f);
    check(gaps == 0);
    check(overlaps <= 2);
};

auto tArea = test("World/tilesCoverTheDisc") = []
{
    auto area = 0.0;

    eachGroundTriangle(
        [&](const Kit::Vertex& a, const Kit::Vertex& b, const Kit::Vertex& c)
        {
            if (isComplete(a) && isComplete(b) && isComplete(c))
                area += turnedArea(a.position, b.position, c.position);
        });

    auto disc = pi * Layout::terrainRadius * Layout::terrainRadius;
    check(std::abs(area / disc - 1.0) < 0.002);
};

auto tFolds = test("World/cliffsDoNotFold") = []
{
    auto folded = 0.0;
    auto whole = 0.0;

    eachGroundTriangle(
        [&](const Kit::Vertex& a, const Kit::Vertex& b, const Kit::Vertex& c)
        {
            auto middle = (a.position + b.position + c.position) * (1.f / 3.f);
            auto radius = length(Vec2 {middle.x, middle.z});

            if (radius < 25.f || radius > 36.f || !isComplete(a) || !isComplete(b)
                || !isComplete(c))
                return;

            auto face = cross(b.position - a.position, c.position - a.position);
            auto area = (double) length(face);
            whole += area;

            if (dot(face, groundNormal(middle.x, middle.z)) < -0.1f * (float) area)
                folded += area;
        });

    check(folded / whole < 0.0005);
};

auto tSound = test("World/meshesAreSound") = []
{
    for (const auto& mesh: world().model.meshes)
        for (const auto& primitive: mesh.primitives)
        {
            auto report = Kit::inspect(primitive);
            check(report.indicesValid);
            check(report.degenerateTriangles == 0);
            check(report.badNormals == 0);
            check(report.badTangents == 0);
        }
};

auto tBoulders = test("World/bouldersKeepClear") = []
{
    const auto& boulders = world().boulders;
    check(boulders.size() >= 20 && boulders.size() <= 30);

    for (const auto& boulder: boulders)
    {
        auto& p = boulder.position;
        auto lift = p.y - groundHeight(p.x, p.z);
        check(lift > -0.05f && lift < 0.4f);
        check(boulder.radius > 0.2f && boulder.radius < 1.6f);
        check(boulder.hullPoints.size() >= 6);
        check(Kit::findNode(world().model, boulder.node) >= 0);

        auto flat = [&](const Vec3& to) { return length(Vec2 {p.x - to.x, p.z - to.z}); };

        for (const auto& stone: stones())
            check(flat(stone.position) > boulder.radius + Layout::padRadius);

        check(flat(Layout::playerStart()) > boulder.radius + 2.f);
        check(flat(Layout::chimeTreePosition()) > boulder.radius + 1.f);
        check(flat({}) > boulder.radius + Layout::shoreRadius);
        check(pathMask(p.x, p.z) < 0.05f);
    }
};

auto tNames = test("World/names") = []
{
    const auto& model = world().model;

    for (auto name: {"terrain.0", "cliff.0", "poolBed", "boulder.0", "backdrop.0"})
        check(Kit::findNode(model, name) >= 0);

    for (auto name: {"ground.meadow",
                     "ground.shore",
                     "ground.poolBed",
                     "ground.pad",
                     "rock.cliff",
                     "rock.boulder",
                     "backdrop"})
        check(Kit::findMaterial(model, name) >= 0);

    auto names = std::set<std::string> {};

    for (const auto& node: model.nodes)
        check(names.insert(node.name).second);
};

auto tBudgets = test("World/budgets") = []
{
    check(drawnTriangles(world().model) < 450000);
    check(world().model.nodes.size() < 80);
};

auto tDeterminism = test("World/sameSeedSameWorld") = []
{
    auto again = World::build({.detail = 0.3f});
    auto other = World::build({.seed = 2, .detail = 0.3f});
    const auto& first = world();

    check(again.boulders.size() == first.boulders.size());
    check(again.model.images[0].rgba == first.model.images[0].rgba);
    check(other.model.images[0].rgba != first.model.images[0].rgba);

    auto same = again.model.meshes.size() == first.model.meshes.size();

    for (auto i = 0; same && i < first.model.meshes.size(); ++i)
        for (auto j = 0; same && j < first.model.meshes[i].primitives.size(); ++j)
        {
            const auto& a = first.model.meshes[i].primitives[j];
            const auto& b = again.model.meshes[i].primitives[j];
            same = a.indices == b.indices && a.vertices.size() == b.vertices.size();

            for (auto v = 0; same && v < a.vertices.size(); ++v)
                same = a.vertices[v].position == b.vertices[v].position
                       && a.vertices[v].colour == b.vertices[v].colour;
        }

    check(same);
    check(!(other.boulders[0].position == first.boulders[0].position));
};
