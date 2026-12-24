#include "NightScene.h"

#include <litho_Core/Layout.h>
#include <litho_FX/Effects.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

// Flags besides the harness's own:
//   --show pulse,halos,beam,aurora   all of them unless given; "none" for none
//   --age seconds                    how long before --time the pulse began
//   --energy 0..1                    the aurora's
//   --beam 0..1                      the beam's intensity
namespace
{
struct Wanted
{
    std::string show = "pulse,halos,beam,aurora";
    float age = 0.3f;
    float energy = 0.f;
    float beam = 1.f;

    bool shows(std::string_view name) const
    {
        return show.find(name) != std::string::npos;
    }
};

// Takes the flag and its value out of the arguments.
std::string takeFlag(std::vector<char*>& arguments,
                     std::string_view name,
                     const std::string& fallback)
{
    auto found = std::ranges::find(arguments, name, [](const char* argument)
                                   { return std::string_view {argument}; });

    if (found == arguments.end() || found + 1 == arguments.end())
        return fallback;

    auto value = std::string {*(found + 1)};
    arguments.erase(found, found + 2);
    return value;
}

float takeNumber(std::vector<char*>& arguments, std::string_view name, float fallback)
{
    return std::stof(takeFlag(arguments, name, std::to_string(fallback)));
}

Litho::Vec3 towardMiddle(const Litho::Vec3& place)
{
    return normalize(Litho::Vec3 {-place.x, 0.f, -place.z});
}

std::vector<Litho::FX::Halo> makeHalos()
{
    auto halos = std::vector<Litho::FX::Halo> {};

    for (const auto& stone: Litho::stones())
    {
        auto place = stone.position + towardMiddle(stone.position) * 0.62f;
        place.y += stone.height * 0.6f;
        halos.push_back({.position = place,
                         .colour = stone.glyphColour,
                         .intensity = stone.index == 1 ? 2.f : 1.f,
                         .radius = 1.2f});
    }

    // Half behind the Heart's edge from the default camera, wholly behind it,
    // and Pip's lantern.
    halos.push_back({.position = {0.27f, 2.6f, -2.f}, .radius = 1.2f});
    halos.push_back({.position = {-0.35f, 4.f, -2.f}, .radius = 1.2f});
    halos.push_back({.position = {0.8f, 1.6f, 15.f},
                     .colour = {1.f, 0.62f, 0.25f},
                     .intensity = 0.8f,
                     .radius = 0.7f});
    return halos;
}
} // namespace

int main(int argc, char** argv)
{
    auto arguments = std::vector<char*> {argv, argv + argc};
    auto wanted = Wanted {};
    wanted.show = takeFlag(arguments, "--show", wanted.show);
    wanted.age = takeNumber(arguments, "--age", wanted.age);
    wanted.energy = takeNumber(arguments, "--energy", wanted.energy);
    wanted.beam = takeNumber(arguments, "--beam", wanted.beam);

    auto scene = makeNightScene();
    scene.camera = {.eye = {3.f, 5.2f, 21.f}, .target = {0.f, 2.2f, 0.f}};
    scene.camera.fovDegrees = 50.f;

    auto effects = Litho::FX::Effects {};
    effects.addTo(scene.options);
    effects.aurora.strength = wanted.shows("aurora") ? 1.f : 0.f;
    effects.aurora.energy = wanted.energy;
    effects.heartBeam.intensity = wanted.shows("beam") ? wanted.beam : 0.f;
    effects.heartBeam.position = Litho::heart().position;

    const auto& stone = Litho::stones()[1];
    auto strike = stone.position + towardMiddle(stone.position) * 0.7f;
    strike.y += 0.9f;

    scene.beforeRender = [&](eacp::GPU::Frame&, Litho::Preview::Frame& frame)
    {
        effects.setTime(frame.time);

        if (wanted.shows("halos"))
            effects.halos.set(makeHalos());

        if (wanted.shows("pulse"))
        {
            effects.pulses.clear();
            effects.pulses.emit({.origin = strike,
                                 .startTime = frame.time - wanted.age,
                                 .colour = stone.glyphColour});
        }
    };

    return Litho::Preview::run(
        (int) arguments.size(), arguments.data(), std::move(scene));
}
