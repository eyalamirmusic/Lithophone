#include <litho_Particles/System.h>
#include <litho_Preview/Preview.h>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <numbers>
#include <string>
#include <string_view>
#include <vector>

// A stand-in for the hollow, and flags on top of the harness's own:
//   --family fireflies|motes|sparks|risers|all   what is drawn (all)
//   --night / --dawn / --day                     how the scene is lit (night)
//   --attract                                    a stone calls the fireflies
//   --burst seconds                              the last strike's age at --time
//   --rise amount                                the finale, from the start
//   --coarse                                     steps of 1/20 s
using namespace EACPModels;
using Litho::Particles::Attractor;
using Litho::Particles::Burst;
using Litho::Particles::Environment;
using Litho::Particles::System;

namespace
{
constexpr auto halfExtent = 40.f;
constexpr auto samplesPerSide = 257;

struct Wishes
{
    std::string_view family {"all"};
    std::string_view light {"night"};
    float endTime = 0.f;
    float burstAge = -1.f;
    float rise = -1.f;
    bool attracts = false;
    bool isCoarse = false;
};

float ease(float from, float to, float value)
{
    auto t = std::clamp((value - from) / (to - from), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

float bowlHeight(float x, float z)
{
    auto r = std::sqrt(x * x + z * z);
    auto azimuth = std::atan2(z, x);
    auto waves = 0.12f * std::sin(x * 0.7f) * std::cos(z * 0.55f);
    auto floor = r < 6.5f ? -0.45f * ease(6.5f, 3.5f, r)
                          : 0.25f * ease(6.5f, 8.5f, r) + 1.55f * ease(8.5f, 24.f, r)
                                + waves * ease(8.5f, 11.f, r);
    auto islet = 0.75f * ease(2.4f, 1.6f, r);
    auto gap = 1.f - ease(0.2f, 0.34f, std::abs(azimuth));
    auto crags =
        1.4f * std::sin(azimuth * 11.f) + 0.9f * std::sin(azimuth * 23.f + r);
    auto rim = (8.5f + crags) * (1.f - 0.92f * gap) * ease(24.f, 31.f, r);
    return floor + islet + rim;
}

int addMaterial(Model& model, const Vec3& colour, float metallic, float roughness)
{
    auto material = Material {};
    material.baseColourFactor = {colour.x, colour.y, colour.z, 1.f};
    material.metallicFactor = metallic;
    material.roughnessFactor = roughness;
    model.materials.add(material);
    return model.materials.size() - 1;
}

void addObject(Model& model, const Primitive& primitive, const TRS& place)
{
    auto mesh = Mesh {};
    mesh.bounds = primitive.bounds;
    mesh.primitives.add(primitive);
    model.meshes.add(mesh);

    auto node = Node {};
    node.meshIndex = model.meshes.size() - 1;
    node.local = place;
    model.nodes.add(node);
}

void addBox(
    Model& model, int material, const Vec3& foot, const Vec3& size, float yaw)
{
    auto box = Primitive {.materialIndex = material};
    appendParallelogram(box, {-1, -1, 1}, {2, 0, 0}, {0, 2, 0});
    appendParallelogram(box, {1, -1, -1}, {-2, 0, 0}, {0, 2, 0});
    appendParallelogram(box, {1, -1, 1}, {0, 0, -2}, {0, 2, 0});
    appendParallelogram(box, {-1, -1, -1}, {0, 0, 2}, {0, 2, 0});
    appendParallelogram(box, {-1, 1, 1}, {2, 0, 0}, {0, 0, -2});
    addObject(model,
              box,
              {.translation = {foot.x, foot.y + size.y * 0.5f, foot.z},
               .rotation = Quat::fromAxisAngle({0, 1, 0}, yaw),
               .scale = {size.x * 0.5f, size.y * 0.5f, size.z * 0.5f}});
}

Vec3 bowlPoint(int column, int row)
{
    auto spacing = 2.f * halfExtent / static_cast<float>(samplesPerSide - 1);
    auto x = static_cast<float>(column) * spacing - halfExtent;
    auto z = static_cast<float>(row) * spacing - halfExtent;
    return {x, bowlHeight(x, z), z};
}

Primitive makeBowl(int material)
{
    auto bowl = Primitive {.materialIndex = material};

    for (int row = 0; row < samplesPerSide; ++row)
        for (int column = 0; column < samplesPerSide; ++column)
        {
            auto east = bowlPoint(column + 1, row) - bowlPoint(column - 1, row);
            auto south = bowlPoint(column, row + 1) - bowlPoint(column, row - 1);
            auto vertex = Vertex {};
            vertex.position = bowlPoint(column, row);
            vertex.normal = normalize(cross(south, east));
            auto along = normalize(east);
            vertex.tangent = {along.x, along.y, along.z, 1.f};
            bowl.vertices.add(vertex);
            bowl.bounds.include(vertex.position);
        }

    for (int row = 0; row < samplesPerSide - 1; ++row)
        for (int column = 0; column < samplesPerSide - 1; ++column)
        {
            auto first = static_cast<std::uint32_t>(row * samplesPerSide + column);
            auto below = first + samplesPerSide;

            for (auto index: {first, below, first + 1, first + 1, below, below + 1})
                bowl.indices.add(index);
        }

    return bowl;
}

Vec3 stonePlace(int index, float reach)
{
    auto angle = (36.f + 72.f * static_cast<float>(index))
                 * std::numbers::pi_v<float> / 180.f;
    auto x = reach * std::cos(angle);
    auto z = reach * std::sin(angle);
    return {x, bowlHeight(x, z), z};
}

Model makeModel()
{
    auto model = Model {};
    auto meadow = addMaterial(model, {0.045f, 0.075f, 0.03f}, 0.f, 0.95f);
    auto stone = addMaterial(model, {0.16f, 0.15f, 0.145f}, 0.f, 0.7f);
    auto water = addMaterial(model, {0.006f, 0.012f, 0.016f}, 0.f, 0.06f);
    addObject(model, makeBowl(meadow), {});

    auto pool = Primitive {.materialIndex = water};
    appendParallelogram(pool, {-6.7f, 0, 6.7f}, {13.4f, 0, 0}, {0, 0, -13.4f});
    addObject(model, pool, {});

    addBox(model, stone, {0.f, 0.2f, 0.f}, {1.1f, 5.2f, 0.8f}, 0.3f);

    for (int index = 0; index < 5; ++index)
        addBox(model,
               stone,
               stonePlace(index, 13.f),
               {1.f, 3.1f - 0.3f * static_cast<float>(index), 0.6f},
               1.3f * static_cast<float>(index));

    return model;
}

// Takes this preview's own flags out of the command line.
Wishes takeWishes(std::vector<char*>& arguments)
{
    auto wishes = Wishes {};
    auto kept = std::vector<char*> {};

    for (std::size_t index = 0; index < arguments.size(); ++index)
    {
        auto flag = std::string_view {arguments[index]};
        auto hasValue = index + 1 < arguments.size();

        if (flag == "--night" || flag == "--dawn" || flag == "--day")
            wishes.light = flag.substr(2);
        else if (flag == "--attract")
            wishes.attracts = true;
        else if (flag == "--coarse")
            wishes.isCoarse = true;
        else if (flag == "--family" && hasValue)
            wishes.family = arguments[++index];
        else if (flag == "--burst" && hasValue)
            wishes.burstAge = std::strtof(arguments[++index], nullptr);
        else if (flag == "--rise" && hasValue)
            wishes.rise = std::strtof(arguments[++index], nullptr);
        else
        {
            if (flag == "--time" && hasValue)
                wishes.endTime = std::strtof(arguments[index + 1], nullptr);

            kept.push_back(arguments[index]);
        }
    }

    arguments = kept;
    return wishes;
}

void light(Litho::Preview::Scene& scene, std::string_view how)
{
    auto isDawn = how == "dawn";
    auto isDay = how == "day";
    scene.sun.elevationDegrees = isDay ? 30.f : isDawn ? 7.f : -7.f;
    scene.sun.azimuthDegrees = isDay ? 215.f : 88.f;
    scene.options.autoExposure.enabled = false;
    scene.options.exposure = isDay ? 1.f : isDawn ? 1.4f : 3.f;
}
} // namespace

int main(int argc, char** argv)
{
    auto arguments = std::vector<char*>(argv, argv + argc);
    auto wishes = takeWishes(arguments);

    auto scene = Litho::Preview::Scene {.title = "Particles"};
    scene.model = makeModel();
    scene.camera = {.eye = {3.f, 3.2f, 21.f}, .target = {0.f, 2.f, 0.f}};
    light(scene, wishes.light);

    auto heights = std::vector<float> {};

    for (int row = 0; row < samplesPerSide; ++row)
        for (int column = 0; column < samplesPerSide; ++column)
            heights.push_back(bowlPoint(column, row).y);

    auto particles = System {7};
    particles.setHeightField(heights, samplesPerSide, halfExtent);
    auto shows = [&](std::string_view family)
    { return wishes.family == "all" || wishes.family == family; };
    particles.show({.fireflies = shows("fireflies"),
                    .motes = shows("motes"),
                    .sparks = shows("sparks"),
                    .risers = shows("risers")});

    if (wishes.rise >= 0.f)
        particles.startRise({0.f, 0.3f, 0.f}, 22.f);

    scene.options.effects.add(&particles.effect());

    auto struck = false;
    auto waiting = 0.f;
    scene.beforeRender =
        [&](eacp::GPU::Frame& gpuFrame, Litho::Preview::Frame& frame)
    {
        auto isNight = wishes.light == "night";
        auto environment = Environment {};
        environment.fireflyAmount = isNight ? 1.f : 0.f;
        environment.brightness = 1.f / frame.options.exposure;
        environment.moteLight =
            isNight ? Vec3 {0.008f, 0.012f, 0.02f} : Vec3 {5.f, 3.1f, 1.5f};
        environment.towardSun =
            isNight ? normalize(Vec3 {-0.6f, 0.6f, 0.3f}) : frame.sun.toward();
        particles.setEnvironment(environment);

        auto stone = stonePlace(0, 13.f) + Vec3 {0.f, 1.5f, 0.f};

        if (wishes.attracts)
            particles.setAttractors(std::array {Attractor {stone, 1.f, 9.f}});

        auto strikeTime = wishes.endTime - wishes.burstAge;

        if (!struck && wishes.burstAge >= 0.f && frame.time >= strikeTime)
        {
            struck = true;
            auto front = normalize(Vec3 {-0.3f, 0.35f, 1.f});
            particles.burst({.position = stone + Vec3 {-0.2f, -0.3f, 0.7f},
                             .direction = front,
                             .count = 320});
        }

        particles.setRise(std::max(wishes.rise, 0.f)
                          * std::min(frame.time * 0.5f, 1.f));
        waiting += frame.delta;

        if (wishes.isCoarse && waiting < 0.0499f)
            return;

        particles.simulate(gpuFrame, waiting);
        waiting = 0.f;
    };

    // The least of each pass's times: other work on the GPU only adds.
    auto passes = std::map<std::string, double> {};
    scene.afterRender = [&](eacp::GPU::Frame&, Litho::Preview::Frame& frame)
    {
        if (wishes.endTime - frame.time > 0.5f)
            return;

        for (const auto& pass: eacp::GPU::Device::shared().lastFrameTimings().passes)
        {
            auto [entry, isNew] = passes.try_emplace(pass.label, pass.milliseconds);
            entry->second = std::min(entry->second, pass.milliseconds);
        }

        if (frame.time + frame.delta * 1.5f > wishes.endTime)
            for (const auto& [label, milliseconds]: passes)
                std::printf("pass %s: %.3f ms\n", label.c_str(), milliseconds);
    };

    auto count = static_cast<int>(arguments.size());
    arguments.push_back(nullptr);
    return Litho::Preview::run(count, arguments.data(), std::move(scene));
}
