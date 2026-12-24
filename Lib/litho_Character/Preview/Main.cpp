#include "IconStage.h"

#include <litho_Anim/Animator.h>
#include <litho_Character/Character.h>
#include <litho_Kit/Kit.h>
#include <litho_Preview/Preview.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>
#include <string_view>

// Pip played by the real animator on plain ground, always centred in the picture:
//   0 idle, 3 run, 5 stop, 6 strike (hits at 6.2), 8 celebrate, 10 listen
// He runs on the spot at the origin, facing +Z.
// --icon with --size 1024x1024 draws the app icon instead.
using namespace Litho;
using namespace Litho::Anim;

namespace
{
constexpr auto rate = 120.f;

struct Show
{
    Show() { pip.reset({}, 0.f); }

    void step()
    {
        auto dt = 1.f / rate;
        auto time = (float) steps / rate;
        ++steps;
        auto at = [&](float moment)
        { return time <= moment && moment < time + dt * 0.999f; };

        auto goal = time > 3.f && time < 5.f ? 4.8f : 0.f;
        auto change = std::clamp(goal - input.velocity.z, -24.f * dt, 24.f * dt);
        input.velocity.z += change;
        input.position += input.velocity * dt;

        if (at(6.f))
            pip.startStrike(input.position + Vec3 {0.f, 0.72f, 0.85f});
        if (at(8.f))
            pip.celebrate();
        if (at(10.f))
            pip.setListening(input.position + Vec3 {3.f, 1.5f, 4.f});

        pip.update(input, dt);
    }

    Animator pip {{.seed = 4}};
    AnimatorInput input;
    int steps = 0;
};

// Removes the flag, as the harness refuses the ones it does not know.
bool takeFlag(int& argc, char** argv, std::string_view flag)
{
    auto end = argv + argc;
    auto kept = std::remove(argv + 1, end, flag);
    auto isGiven = kept != end;
    argc = (int) (kept - argv);
    return isGiven;
}

void addGround(Kit::Model& model)
{
    auto dust = Kit::addMaterial(model, "ground", {0.20f, 0.185f, 0.165f}, 0.9f);
    auto ground = Kit::makeHeightGrid({.minimum = {-60.f, -60.f},
                                       .maximum = {60.f, 60.f},
                                       .columns = 8,
                                       .rows = 8});
    Kit::addObject(model, "ground", std::move(ground), dust);
}
} // namespace

int main(int argc, char** argv)
{
    auto scene = Preview::Scene {.title = "Pip"};
    auto& model = scene.model;
    auto isIcon = takeFlag(argc, argv, "--icon");

    if (!isIcon)
        addGround(model);

    auto before = std::chrono::steady_clock::now();
    auto content = Character::build();
    auto spent = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - before);
    std::printf("built Pip in %.0f ms\n", spent.count());

    auto added = Kit::appendModel(model, content.model);
    auto nodes = std::array<int, (std::size_t) jointCount> {};

    for (auto index = 0; index < jointCount; ++index)
        nodes[(std::size_t) index] =
            added.nodes + Kit::findNode(content.model, name((Joint) index));

    auto show = std::make_shared<Show>();

    scene.camera = {.eye = {1.1f, 0.95f, 1.9f}, .target = {0.f, 0.50f, 0.f}};
    scene.camera.fovDegrees = 34.f;

    auto mask = IconMask {};

    if (isIcon)
    {
        setIconStage(scene);
        scene.afterRender = [&mask](eacp::GPU::Frame& gpuFrame, Preview::Frame&)
        { mask.drawOver(gpuFrame); };
    }

    scene.onFrame = [=](Preview::Frame& frame)
    {
        while ((float) show->steps / rate < frame.time)
            show->step();

        auto pose = EACPModels::restPose(frame.model);

        for (auto index = std::size_t {0}; index < nodes.size(); ++index)
            pose.locals[nodes[index]] = show->pip.localPose()[index];

        // A short antenna with a big bulb still reads in a small icon.
        if (isIcon)
        {
            pose.locals[nodes[(std::size_t) Joint::Antenna0]].scale = {
                0.65f, 0.65f, 0.65f};
            pose.locals[nodes[(std::size_t) Joint::Antenna2]].scale = {
                2.1f, 2.1f, 2.1f};
        }

        // Running on the spot, so that fixed cameras see all of it.
        pose.locals[nodes[0]].translation -= show->input.position;
        frame.pose.update(frame.model, pose);
    };

    return Preview::run(argc, argv, std::move(scene));
}
