#include <litho_Kit/Kit.h>

#include <NanoTest/NanoTest.h>

#include <cmath>
#include <cstdio>

using namespace nano;
using namespace Litho::Kit;

namespace
{
bool near(float a, float b, float allowed)
{
    return std::abs(a - b) <= allowed;
}

bool soundClosed(const char* name, const Primitive& primitive)
{
    auto report = inspect(primitive);
    auto good = report.sound() && report.watertight() && report.volume > 0.f
                && primitive.indices.size() > 0;

    if (!good)
        std::printf("%s: valid %d, degenerate %d, normals %d, tangents %d, open %d, "
                    "volume %f\n",
                    name,
                    (int) report.indicesValid,
                    report.degenerateTriangles,
                    report.badNormals,
                    report.badTangents,
                    report.openEdges,
                    (double) report.volume);

    return good;
}

// Every triangle must face the way its vertices' normals point.
bool facesItsNormals(const Primitive& primitive)
{
    for (auto i = 0; i + 2 < primitive.indices.size(); i += 3)
    {
        auto& a = primitive.vertices[(int) primitive.indices[i]];
        auto& b = primitive.vertices[(int) primitive.indices[i + 1]];
        auto& c = primitive.vertices[(int) primitive.indices[i + 2]];
        auto face = cross(b.position - a.position, c.position - a.position);

        if (dot(face, a.normal + b.normal + c.normal) <= 0.f)
            return false;
    }

    return true;
}

// Positions follow uv0 along the tangent and against the bitangent.
bool tangentsFollowTexture(const Primitive& primitive)
{
    auto wrong = 0;
    auto counted = 0;

    for (auto i = 0; i + 2 < primitive.indices.size(); i += 3)
    {
        auto& a = primitive.vertices[(int) primitive.indices[i]];
        auto& b = primitive.vertices[(int) primitive.indices[i + 1]];
        auto& c = primitive.vertices[(int) primitive.indices[i + 2]];
        auto uv1 = b.uv0 - a.uv0;
        auto uv2 = c.uv0 - a.uv0;
        auto area = uv1.x * uv2.y - uv2.x * uv1.y;

        if (std::abs(area) < 1.e-10f)
            continue;

        auto along = ((b.position - a.position) * uv2.y
                      - (c.position - a.position) * uv1.y)
                     / area;
        auto down = ((c.position - a.position) * uv1.x
                     - (b.position - a.position) * uv2.x)
                    / area;
        auto tangent = a.tangent.xyz();
        auto bitangent = cross(a.normal, tangent) * a.tangent.w;
        ++counted;

        if (dot(along, tangent) <= 0.f || dot(down, bitangent) >= 0.f)
            ++wrong;
    }

    if (wrong * 200 > counted)
        std::printf("%d of %d triangles disagree\n", wrong, counted);

    return counted > 0 && wrong * 200 <= counted;
}

Lathe vase()
{
    return {.profile = {{0.f, 0.f},
                        {0.2f, 0.f, true},
                        {0.32f, 0.3f},
                        {0.12f, 0.7f},
                        {0.18f, 0.8f, true},
                        {0.15f, 0.8f, true},
                        {0.09f, 0.7f},
                        {0.28f, 0.3f},
                        {0.f, 0.05f}},
            .segments = 32,
            .bevel = 0.01f};
}

Sweep curl()
{
    auto sweep = Sweep {};

    for (auto i = 0; i < 9; ++i)
    {
        auto t = (float) i / 8.f;
        auto turn = 7.f * t;
        sweep.path.add({{0.4f * std::cos(turn), t, 0.4f * std::sin(turn)},
                        0.1f - 0.07f * t,
                        t});
    }

    return sweep;
}

Vector<Vec2> star()
{
    auto outline = Vector<Vec2> {};

    for (auto i = 0; i < 10; ++i)
    {
        auto radius = i % 2 == 0 ? 0.5f : 0.22f;
        auto turn = 0.6283185f * (float) i;
        outline.add({radius * std::cos(turn), radius * std::sin(turn)});
    }

    return outline;
}

struct Named
{
    const char* name;
    Primitive primitive;
};

Vector<Named> closedShapes()
{
    auto shapes = Vector<Named> {};
    shapes.add({"box", makeRoundedBox()});
    shapes.add({"sharp box", makeRoundedBox({.size = {2, 1, 0.5f}, .bevel = 0.f})});
    shapes.add({"divided box", makeRoundedBox({.faceDivisions = 7, .uvPerMetre = 0})});
    shapes.add({"sphere", makeSphere()});
    shapes.add({"cube sphere", makeCubeSphere()});
    shapes.add({"capsule", makeCapsule()});
    shapes.add({"long capsule", makeCapsule({.radius = 0.1f, .bodyRings = 6})});
    shapes.add({"cylinder", makeCylinder()});
    shapes.add({"sharp cylinder", makeCylinder({.bodyRings = 4, .bevel = 0.f})});
    shapes.add({"cone", makeCylinder({.topRadius = 0.f})});
    shapes.add({"torus", makeTorus()});
    shapes.add({"vase", makeLathe(vase())});
    shapes.add({"curl", makeSweep(curl())});

    auto flat = curl();
    flat.ends = PathEnds::Flat;
    shapes.add({"flat curl", makeSweep(flat)});

    auto square = flat;
    square.section = {{1, -1}, {1, 1}, {-1, 1}, {-1, -1}};
    shapes.add({"square curl", makeSweep(square)});

    auto ring = Sweep {.closed = true};

    for (auto i = 0; i < 6; ++i)
    {
        auto turn = 1.0471976f * (float) i;
        ring.path.add({{std::cos(turn), 0.3f * std::sin(2.f * turn), std::sin(turn)}});
    }

    shapes.add({"closed sweep", makeSweep(ring)});
    shapes.add({"star", makeExtrusion({.outline = star()})});
    shapes.add({"sharp star", makeExtrusion({.outline = star(), .bevel = 0.f})});
    shapes.add({"rock", makeRock()});
    shapes.add({"hewn rock",
                makeRock({.size = {1, 3, 0.8f}, .squareness = 0.7f, .cuts = 14})});
    return shapes;
}
} // namespace

auto tClosed = test("Mesh/closedShapesAreSoundAndWatertight") = []
{
    for (auto& shape: closedShapes())
        check(soundClosed(shape.name, shape.primitive));
};

auto tFacing = test("Mesh/trianglesFaceTheirNormals") = []
{
    for (auto& shape: closedShapes())
    {
        auto good = facesItsNormals(shape.primitive);

        if (!good)
            std::printf("%s faces away from its normals\n", shape.name);

        check(good);
    }
};

auto tTangents = test("Mesh/tangentsFollowTheTexture") = []
{
    for (auto& shape: closedShapes())
    {
        auto good = tangentsFollowTexture(shape.primitive);

        if (!good)
            std::printf("%s: tangents disagree with uv0\n", shape.name);

        check(good);
    }
};

auto tVolumes = test("Mesh/volumesMatchTheFormulas") = []
{
    auto volume = [](const Primitive& primitive) { return inspect(primitive).volume; };

    check(near(volume(makeRoundedBox({.size = {2, 1, 0.5f}, .bevel = 0.f})), 1.f, 1.e-3f));
    check(near(volume(makeSphere({.segments = 128, .rings = 64})), 0.5236f, 2.e-3f));
    check(near(volume(makeCubeSphere({.divisions = 48})), 0.5236f, 2.e-3f));
    check(near(volume(makeTorus()), 0.2221f, 5.e-3f));
    check(near(volume(makeCapsule()), 0.1636f, 3.e-3f));
    check(near(volume(makeCylinder({.bevel = 0.f})), 0.7854f, 5.e-3f));
};

auto tHeightGrid = test("Mesh/heightGrid") = []
{
    auto grid = makeHeightGrid({.columns = 20,
                                .rows = 10,
                                .height = [](float x, float z)
                                { return 0.2f * x + 0.1f * std::sin(3.f * z); }});
    check(grid.vertices.size() == 21 * 11);
    check(grid.indices.size() == 20 * 10 * 6);
    check(inspect(grid).sound());
    check(facesItsNormals(grid));
    check(tangentsFollowTexture(grid));
};

auto tCounts = test("Mesh/latheAndSweepCounts") = []
{
    // Two straight runs of two rings, none on the axis.
    auto lathe = makeLathe({.profile = {{0.5f, 0.f}, {0.4f, 0.5f, true}, {0.5f, 1.f}},
                            .segments = 12});
    check(lathe.vertices.size() == 4 * 13);
    check(lathe.indices.size() == 2 * 12 * 6);

    auto sweep = makeSweep({.path = {{{0, 0, 0}}, {{0, 1, 0}}, {{0, 2, 1}}},
                            .sides = 10,
                            .stepsPerSpan = 4,
                            .ends = PathEnds::Open});
    check(sweep.vertices.size() == 9 * 11);
    check(sweep.indices.size() == 8 * 10 * 6);
};

auto tSeams = test("Mesh/texturesWrapInWholeRepeats") = []
{
    auto sphere = makeSphere({.radius = 0.4f, .uvPerMetre = 1.7f});
    auto widest = 0.f;

    for (auto& vertex: sphere.vertices)
        widest = std::max(widest, vertex.uv0.x);

    check(near(widest, std::round(widest), 1.e-4f));
};

auto tOperations = test("Mesh/operationsKeepMeshesSound") = []
{
    auto mesh = makeCubeSphere({.divisions = 12});
    displace(mesh,
             [](const Vertex& vertex)
             { return 0.05f * std::sin(9.f * vertex.position.y); });
    check(soundClosed("displaced", mesh));

    transform(mesh, Mat4::scale({-1.f, 2.f, 0.5f}));
    check(soundClosed("mirrored", mesh));
    check(tangentsFollowTexture(mesh));

    for (auto project: {0, 1, 2})
    {
        auto copy = makeRock({.divisions = 12});

        if (project == 0)
            projectBox(copy, 2.f);
        else if (project == 1)
            projectCylindrical(copy, 2.f);
        else
            projectPlanar(copy, {0, 0, 1}, 2.f);

        check(soundClosed("projected", copy));

        // Round the axis, texture folds where the top of a rock dips.
        if (project == 0)
            check(tangentsFollowTexture(copy));
    }

    auto box = makeRoundedBox({.bevel = 0.f});
    recomputeNormals(box, 180.f);
    check(near(std::abs(box.vertices[0].normal.x), 0.57735f, 1.e-3f));
    recomputeNormals(box, 30.f);
    check(soundClosed("faceted", box));

    for (auto& vertex: box.vertices)
    {
        auto& n = vertex.normal;
        check(near(std::max({std::abs(n.x), std::abs(n.y), std::abs(n.z)}), 1.f, 1.e-4f));
    }

    auto two = makeSphere();
    auto count = two.vertices.size();
    append(two, transformed(makeSphere(), {.translation = {3, 0, 0}}));
    check(two.vertices.size() == 2 * count && soundClosed("two", two));
    check(near(two.bounds.maximum.x, 3.5f, 1.e-4f));

    weld(two);
    check(soundClosed("welded", two));
};

auto tOcclusion = test("Mesh/occlusionDarkensCrevices") = []
{
    auto ball = makeCubeSphere({.divisions = 8});
    bakeOcclusion(ball);

    for (auto& vertex: ball.vertices)
        check(vertex.colour.x > 0.99f);

    auto pair = makeCubeSphere({.divisions = 16});
    append(pair,
           transformed(makeCubeSphere({.divisions = 16}), {.translation = {0.9f, 0, 0}}));
    auto openness = measureOcclusion(pair, {.distance = 1.f});
    auto inside = 1.f;
    auto outside = 0.f;

    for (auto i = 0; i < pair.vertices.size(); ++i)
    {
        auto& p = pair.vertices[i].position;

        if (p.x < -0.49f)
            outside = openness[i];

        if (near(p.x, 0.4f, 0.05f) && p.y > 0.2f)
            inside = std::min(inside, openness[i]);
    }

    if (outside <= 0.95f || inside >= 0.75f)
        std::printf("openness outside %f, inside %f\n", (double) outside, (double) inside);

    check(outside > 0.95f && inside < 0.75f);
};

auto tHull = test("Mesh/hullPointsAreFewAndReachTheBounds") = []
{
    auto rock = makeRock({.size = {1, 2, 0.7f}, .cuts = 6});

    for (auto limit: {8, 24, 60})
    {
        auto points = hullPoints(rock, limit);
        auto bounds = Bounds {};

        for (auto& point: points)
            bounds.include(point);

        check(points.size() <= limit && points.size() >= 6);
        check(bounds == rock.bounds);
    }
};

auto tRepeatable = test("Mesh/rocksRepeatPerSeed") = []
{
    auto a = makeRock({.divisions = 8, .cuts = 5, .seed = 4});
    auto b = makeRock({.divisions = 8, .cuts = 5, .seed = 4});
    auto c = makeRock({.divisions = 8, .cuts = 5, .seed = 5});
    auto same = true;
    auto other = false;

    for (auto i = 0; i < std::min(a.vertices.size(), c.vertices.size()); ++i)
    {
        same = same && a.vertices[i].position == b.vertices[i].position;
        other = other || a.vertices[i].position != c.vertices[i].position;
    }

    check(same && other);
};
