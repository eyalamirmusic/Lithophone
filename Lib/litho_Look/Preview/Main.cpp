#include "StandInLevel.h"

#include <litho_Core/Dawn.h>
#include <litho_Core/Layout.h>
#include <litho_Look/Look.h>
#include <litho_Preview/Preview.h>

#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <vector>

namespace
{
namespace Look = Litho::Look;

struct Choices
{
    float dawn = 0.f;
    Look::Quality quality = Look::Quality::High;
    bool fromWest = false;
    bool probes = false;

    // What the harness gets to see.
    std::vector<char*> rest;
};

Choices parse(int argc, char** argv)
{
    auto choices = Choices {};

    for (auto index = 0; index < argc; ++index)
    {
        auto argument = std::string_view {argv[index]};

        if (argument == "--dawn" && index + 1 < argc)
            choices.dawn = std::strtof(argv[++index], nullptr);
        else if (argument == "--low")
            choices.quality = Look::Quality::Low;
        else if (argument == "--west")
            choices.fromWest = true;
        else if (argument == "--probe")
            choices.probes = true;
        else
            choices.rest.push_back(argv[index]);
    }

    return choices;
}

// The sky's light every step of dawn, for picking exposures without pictures.
void printProbe()
{
    constexpr auto steps = 36;

    for (auto step = 0; step <= steps; ++step)
    {
        auto dawn = (float) step / steps;
        auto frame = Look::at(dawn);
        auto sky = Look::Blocks::Atmosphere {frame.atmosphere};
        auto key = Look::keyLightOf(sky, frame.keyLightScale);
        auto up = sky.getRadiance({0.f, 1.f, 0.f});
        auto north = sky.getRadiance({0.f, 0.17f, -0.985f});
        auto east = sky.getRadiance({0.9962f, 0.0872f, 0.f});
        std::printf("%.2f %s %.3f (%.2f %.2f %.2f) up %.3f %.3f %.3f north %.3f "
                    "%.3f %.3f east %.3f %.3f %.3f exp %.2f\n",
                    dawn,
                    key.isMoon ? "moon" : "sun ",
                    key.intensity,
                    key.colour.x,
                    key.colour.y,
                    key.colour.z,
                    up.x,
                    up.y,
                    up.z,
                    north.x,
                    north.y,
                    north.z,
                    east.x,
                    east.y,
                    east.z,
                    frame.exposure);
    }
}

void fillPool(EACPModels::Render::RenderOptions& options)
{
    auto& water = options.waterSurface;
    water.enabled = true;
    water.origin = {-Litho::Layout::poolRadius - 0.3f,
                    -Litho::Layout::poolRadius - 0.3f};
    water.size = water.origin * -2.f;
    water.level = Litho::Layout::waterLevel;
    water.depth = Litho::Layout::poolDepth;
}

// Undoes the design's azimuth (from +X toward +Z) into the harness's.
void placeSun(Litho::Preview::Sun& sun, const Litho::Vec3& toward)
{
    sun.elevationDegrees = Litho::degrees(std::asin(toward.y));
    sun.azimuthDegrees = 90.f - Litho::degrees(Litho::azimuthOf(toward));
}
} // namespace

int main(int argc, char** argv)
{
    auto choices = parse(argc, argv);

    if (choices.probes)
    {
        printProbe();
        return 0;
    }

    auto look = Look::at(choices.dawn, choices.quality);

    auto scene = Litho::Preview::Scene {.title = "Lithophone Look"};
    scene.model = Look::makeStandInLevel();
    scene.atmosphere = look.atmosphere;
    placeSun(scene.sun, look.atmosphere.towardSun);
    scene.sun.intensity = look.keyLightScale;

    for (auto& material: scene.model.materials)
        material.emissiveStrength *= look.emissiveScale;

    auto start = Litho::Layout::playerStart();
    scene.camera = {.eye = {start.x, start.y + 1.7f, start.z},
                    .target = {0.f, 2.1f, 0.f},
                    .fovDegrees = 55.f};

    if (choices.fromWest)
        scene.camera = {.eye = {-16.f, 3.4f, -2.5f},
                        .target = {0.f, 2.5f, -0.6f},
                        .fovDegrees = 55.f};

    scene.options.rtGlobalIllumination = false;
    Look::apply(look, scene.options);
    fillPool(scene.options);

    return Litho::Preview::run(
        (int) choices.rest.size(), choices.rest.data(), std::move(scene));
}
