#include "Analysis.h"

#include <NanoTest/NanoTest.h>

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <numbers>

using namespace nano;
using namespace Litho::Audio;
using namespace Litho::Audio::Testing;

namespace
{
struct Step
{
    double time;
    std::function<void(Engine&)> send;
};

Vec3 stonePosition(int stone)
{
    auto azimuth =
        (36.f + 72.f * static_cast<float>(stone)) * std::numbers::pi_v<float> / 180.f;
    return {13.f * std::cos(azimuth), 1.8f, 13.f * std::sin(azimuth)};
}

// Thirty seconds of the game as it might be played.
std::vector<Step> makeScript()
{
    auto script = std::vector<Step> {};
    auto add = [&](double time, std::function<void(Engine&)> send)
    { script.push_back({time, std::move(send)}); };

    // The Heart sings, then calls a phrase through three stones.
    add(0.2, [](Engine& e) { e.heartNote(0.9f); });

    auto time = 2.2;

    for (auto stone: {0, 2, 3})
    {
        add(time,
            [stone](Engine& e) { e.singStone(stone, 0.85f, stonePosition(stone)); });
        time += 0.8;
    }

    // Pip runs over every surface, jumps and lands.
    constexpr auto feet = Vec3 {0.5f, 0.f, 14.f};
    time = 6.0;

    for (auto surface:
         {Surface::Grass, Surface::Pebbles, Surface::Water, Surface::Stone})
    {
        for (auto i = 0; i < 5; ++i)
        {
            add(time,
                [=](Engine& e)
                { e.footstep(surface, i % 2 == 0 ? 0.7f : 0.6f, feet); });
            time += 0.28;
        }
    }

    add(11.8, [=](Engine& e) { e.jump(feet); });
    add(12.4, [=](Engine& e) { e.land(Surface::Stone, 0.8f, feet); });

    // The answer.
    time = 13.2;

    for (auto stone: {0, 2, 3})
    {
        add(time, [=](Engine& e) { e.whoosh(0.8f, feet); });
        add(time + 0.18,
            [stone](Engine& e)
            {
                auto position = stonePosition(1);
                e.strikeStone(stone, 0.85f, {position.x, 1.f, position.z});
                e.cue(Cue::Correct);
            });
        time += 1.1;
    }

    add(17.0, [](Engine& e) { e.cue(Cue::RoundComplete); });

    for (auto i = 0; i < 6; ++i)
    {
        auto size = static_cast<float>(i % 5) * 0.25f;
        add(19.5 + 0.17 * i,
            [=](Engine& e)
            { e.impact(Body::Chime, size, 0.35f + 0.1f * size, {-8.f, 3.f, 10.f}); });
        add(20.8 + 0.09 * i,
            [=](Engine& e)
            { e.impact(Body::Rock, size, 0.8f - 0.1f * i, {3.f, 0.f, 12.f}); });
    }

    add(22.0, [](Engine& e) { e.strikeStone(1, 0.9f, stonePosition(1)); });
    add(22.6, [](Engine& e) { e.hush(); e.cue(Cue::Wrong); });
    add(24.0, [](Engine& e) { e.cue(Cue::Finale); e.heartNote(1.f); });

    return script;
}

auto tDemo = test("Audio/demo") = []
{
    auto stage = Stage {};
    auto script = makeScript();
    auto now = 0.0;

    for (auto& step: script)
    {
        stage.render(std::max(step.time - now, 0.0));
        now = std::max(now, step.time);
        step.send(stage.engine);
    }

    stage.render(30.0 - now);

    // Another location than /tmp would lose the file the next person looks for.
    auto path = std::string {"/tmp/lithophone_audio_demo.wav"};

    if (!std::filesystem::exists("/tmp"))
        path = (std::filesystem::temp_directory_path() / "lithophone_audio_demo.wav")
                   .string();

    check(writeWav(stage.clip, path));
    check(stage.clip.isFinite());
    check(stage.clip.peak() < 1.f);

    std::printf("demo %s, peak %.1f dB, rms %.1f dB\nper second:",
                path.c_str(),
                toDecibels(stage.clip.peak()),
                toDecibels(stage.clip.rms(0.0, 30.0)));

    for (auto second = 0; second < 30; ++second)
        std::printf(" %.0f", toDecibels(stage.clip.rms(second, second + 1.0)));

    std::printf("\n");
};
} // namespace
