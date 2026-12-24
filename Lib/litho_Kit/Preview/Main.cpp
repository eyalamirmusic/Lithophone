#include <litho_Kit/Kit.h>
#include <litho_Preview/Preview.h>

using namespace Litho::Kit;

namespace
{
Lathe vase()
{
    return {.profile = {{0.f, 0.f},
                        {0.26f, 0.f, true},
                        {0.30f, 0.05f, true},
                        {0.44f, 0.42f},
                        {0.36f, 0.85f},
                        {0.17f, 1.10f},
                        {0.18f, 1.24f},
                        {0.27f, 1.36f, true},
                        {0.24f, 1.36f, true},
                        {0.15f, 1.23f},
                        {0.14f, 1.10f},
                        {0.33f, 0.85f},
                        {0.40f, 0.42f},
                        {0.f, 0.06f}},
            .segments = 96,
            .curveSteps = 10,
            .bevel = 0.012f,
            .bevelSegments = 4,
            .uvPerMetre = 1.f};
}

Sweep curl()
{
    auto sweep = Sweep {.sides = 32, .stepsPerSpan = 12, .uvPerMetre = 2.f};

    for (auto i = 0; i < 15; ++i)
    {
        auto t = (float) i / 14.f;
        auto turn = 11.f * t;
        auto reach = 0.46f * (1.f - 0.72f * t);
        sweep.path.add({{reach * std::cos(turn), 0.1f + 1.25f * t, reach * std::sin(turn)},
                        0.1f - 0.07f * t});
    }

    return sweep;
}
} // namespace

int main(int argc, char** argv)
{
    auto scene = Litho::Preview::Scene {.title = "Kit Preview"};
    auto& model = scene.model;

    auto granite = addMaterial(model, makeGranite());
    auto painted = addMaterial(model, makePaintedMetal());
    auto red = addMaterial(model,
                           makePaintedMetal({.paint = srgb(0xa8321f),
                                             .wear = 0.25f,
                                             .wearMask = tileEdges(1024, 0.06f),
                                             .seed = 2}));
    auto brass = addMaterial(model, makeBrass());
    auto ground = addMaterial(model, "ground", srgb(0x77736c), 0.9f);

    auto place = [&](const char* name,
                     Primitive primitive,
                     int material,
                     const Vec3& at,
                     float turn = 0.f)
    {
        auto placement =
            TRS {.translation = at, .rotation = Quat::fromAxisAngle({0, 1, 0}, turn)};

        // Baked in place, for the shade where things meet the ground.
        transform(primitive, placement);
        bakeOcclusion(primitive, {.distance = 0.5f, .ground = true});
        addObject(model, name, std::move(primitive), material);
    };

    place("rock",
          makeRock({.size = {1.5f, 1.9f, 1.2f},
                    .divisions = 96,
                    .squareness = 0.55f,
                    .cuts = 16,
                    .seed = 3}),
          granite,
          {-2.9f, 0.85f, -0.2f});
    place("vase", makeLathe(vase()), painted, {-1.35f, 0.f, 0.f});
    place("box",
          makeRoundedBox({.size = {0.9f, 0.9f, 0.9f},
                          .bevel = 0.05f,
                          .bevelSegments = 5,
                          .faceDivisions = 12,
                          .uvPerMetre = 0.f}),
          red,
          {0.f, 0.45f, 0.f},
          0.6f);
    place("curl", makeSweep(curl()), brass, {1.35f, 0.f, -0.1f});
    place("torus",
          makeTorus({.radius = 0.36f, .tubeRadius = 0.12f, .uvPerMetre = 2.f}),
          brass,
          {2.5f, 0.12f, 0.35f});
    place("capsule",
          makeCapsule({.radius = 0.2f, .height = 0.95f, .uvPerMetre = 1.f}),
          painted,
          {3.2f, 0.475f, -0.35f});

    auto ball = makeCubeSphere({.radius = 0.34f, .divisions = 64});
    displace(ball,
             [](const Vertex& vertex)
             {
                 auto& p = vertex.position;
                 return 0.035f * std::sin(24.f * p.x) * std::sin(24.f * p.y)
                        * std::sin(24.f * p.z);
             });
    place("displaced sphere", ball, granite, {-1.75f, 0.33f, 1.3f});

    auto floor = makeHeightGrid({.minimum = {-40, -40},
                                 .maximum = {40, 40},
                                 .columns = 2,
                                 .rows = 2});
    addObject(model, "ground", floor, ground);

    scene.camera = {.eye = {0.2f, 2.f, 6.6f}, .target = {0.1f, 0.62f, 0.f}};
    scene.sun = {.elevationDegrees = 34.f, .azimuthDegrees = -48.f};
    return Litho::Preview::run(argc, argv, std::move(scene));
}
