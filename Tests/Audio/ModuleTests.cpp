#include "Analysis.h"

#include <NanoTest/NanoTest.h>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <string>

using namespace nano;
using namespace Litho::Audio;
using namespace Litho::Audio::Testing;

namespace
{
// Four metres in front of the default listener.
constexpr auto ahead = Vec3 {0.f, 1.5f, 14.f};

struct NamedEvent
{
    std::string name;
    std::function<void(Engine&)> send;
    double seconds = 1.0;
};

std::vector<NamedEvent> everyEvent()
{
    auto events = std::vector<NamedEvent> {};

    for (auto i = 0; i < numStones; ++i)
        events.push_back({"strike " + std::to_string(i),
                          [i](Engine& e) { e.strikeStone(i, 0.8f, ahead); }});

    events.push_back({"soft strike", [](Engine& e) { e.strikeStone(0, 0.2f, ahead); }});
    events.push_back({"sing", [](Engine& e) { e.singStone(2, 0.8f, ahead); }});
    events.push_back({"heart", [](Engine& e) { e.heartNote(0.8f); }});

    constexpr auto bodies = std::array {"rock", "chime", "mallet", "pip"};

    for (auto i = 0; i < 4; ++i)
        for (auto size: {0.1f, 0.9f})
            events.push_back(
                {std::string {bodies[static_cast<std::size_t>(i)]}
                     + (size < 0.5f ? " small" : " big"),
                 [=](Engine& e)
                 { e.impact(static_cast<Body>(i), size, 0.8f, ahead); }});

    constexpr auto surfaces = std::array {"grass", "stone", "pebbles", "water"};

    for (auto i = 0; i < 4; ++i)
    {
        auto name = std::string {surfaces[static_cast<std::size_t>(i)]};
        events.push_back({name + " step",
                          [=](Engine& e)
                          { e.footstep(static_cast<Surface>(i), 0.7f, ahead); }});
        events.push_back({name + " land",
                          [=](Engine& e)
                          { e.land(static_cast<Surface>(i), 0.8f, ahead); }});
    }

    events.push_back({"jump", [](Engine& e) { e.jump(ahead); }});
    events.push_back({"whoosh", [](Engine& e) { e.whoosh(0.8f, ahead); }});
    events.push_back({"soft splash", [](Engine& e) { e.splash(0.1f, ahead); }});
    events.push_back({"splash", [](Engine& e) { e.splash(1.f, ahead); }});
    events.push_back({"wade", [](Engine& e) { e.wade(1.f, ahead); }});

    constexpr auto cues = std::array {"correct", "wrong", "round", "finale"};

    for (auto i = 0; i < 4; ++i)
        events.push_back({std::string {"cue "} + cues[static_cast<std::size_t>(i)],
                          [=](Engine& e) { e.cue(static_cast<Cue>(i)); },
                          i == 3 ? 5.0 : 2.0});

    return events;
}

double timeTo(const std::function<bool()>& reached, Stage& stage, double limit)
{
    constexpr auto step = 0.005;

    for (auto time = 0.0; time < limit; time += step)
    {
        if (reached())
            return time;

        stage.render(step);
    }

    return limit;
}

// When a stone's own resonator has lost 60 dB.
double ringTime(int stone)
{
    auto stage = Stage {};
    stage.engine.strikeStone(stone, 1.f, ahead);
    stage.render(0.05);
    auto start = stage.engine.levels().stones[static_cast<std::size_t>(stone)];
    auto fallen = [&]
    {
        return stage.engine.levels().stones[static_cast<std::size_t>(stone)]
               < start * 0.001f;
    };
    return timeTo(fallen, stage, 12.0);
}

double onsetTime(const std::function<void(Engine&)>& send, int stone)
{
    auto envelope = std::vector<float> {};
    auto stage = Stage {48000.0, 48};
    send(stage.engine);

    for (auto i = 0; i < 800; ++i)
    {
        stage.render(0.001);
        envelope.push_back(
            stage.engine.levels().stones[static_cast<std::size_t>(stone)]);
    }

    auto peak = *std::max_element(envelope.begin(), envelope.end());
    auto i = 0;

    while (envelope[static_cast<std::size_t>(i)] < 0.9f * peak)
        ++i;

    return i * 0.001;
}

double microsecondsPerBlock(Stage& stage)
{
    constexpr auto numBlocks = 400;
    auto left = std::vector<float>(512);
    auto right = std::vector<float>(512);
    auto start = std::chrono::steady_clock::now();

    for (auto i = 0; i < numBlocks; ++i)
        stage.engine.renderOffline(left.data(), right.data(), 512);

    auto elapsed = std::chrono::steady_clock::now() - start;
    return std::chrono::duration<double, std::micro>(elapsed).count() / numBlocks;
}

class ToneSource final : public Source
{
public:
    void prepare(double sampleRate, int maxBlockSize) override
    {
        step = 220.0 / sampleRate;
        largest = maxBlockSize;
    }

    void render(float* left, float* right, int numSamples) noexcept override
    {
        for (auto i = 0; i < numSamples; ++i)
        {
            left[i] = right[i] =
                0.2f * static_cast<float>(std::sin(6.283185307 * phase));
            phase += step;
        }

        if (broken)
            left[0] = std::numeric_limits<float>::quiet_NaN();
    }

    bool broken = false;
    int largest = 0;

private:
    double phase = 0.0;
    double step = 0.0;
};

auto tEveryEvent = test("Audio/every event sounds") = []
{
    std::printf("event          peak dB   rms dB  centroid Hz\n");

    for (auto& event: everyEvent())
    {
        auto stage = Stage {};
        event.send(stage.engine);
        stage.render(event.seconds);

        auto peak = stage.clip.peak();
        check(stage.clip.isFinite(), event.name);
        check(peak > 0.01f, event.name);
        check(peak < 1.f, event.name);
        std::printf("%-14s %7.1f %8.1f %8.0f\n",
                    event.name.c_str(),
                    toDecibels(peak),
                    toDecibels(stage.clip.rms(0.0, event.seconds)),
                    spectralCentroid(stage.clip.mono(0.0, 0.35), 48000.0));
    }
};

auto tPitch = test("Audio/stones are in tune at every sample rate") = []
{
    for (auto rate: {44100.0, 48000.0, 96000.0})
    {
        for (auto i = 0; i < numStones; ++i)
        {
            auto stage = Stage {rate};
            stage.engine.strikeStone(i, 0.8f, ahead);
            stage.render(2.5);

            auto tuning = Settings {}.stones[static_cast<std::size_t>(i)].frequency;
            auto ring = stage.clip.mono(0.3, 2.3);
            auto found = strongestNear(ring, tuning, 0.03, rate);
            auto error = found / tuning - 1.0;
            check(std::abs(error) < 0.01);

            auto main = magnitudeAt(ring, tuning, rate);
            check(main > 1.5 * magnitudeAt(ring, tuning * 0.5, rate));
            check(main > 1.5 * magnitudeAt(ring, tuning * 2.0, rate));

            if (rate == 48000.0)
                std::printf("stone %d pitch error %.3f%%\n", i, error * 100.0);
        }
    }
};

auto tRing = test("Audio/bigger stones ring longer") = []
{
    auto previous = 100.0;

    for (auto i = 0; i < numStones; ++i)
    {
        auto time = ringTime(i);
        std::printf("stone %d rings %.2f s\n", i, time);
        check(time > 3.8 && time < 6.4);
        check(time < previous);
        previous = time;
    }
};

auto tVelocity = test("Audio/velocity adds level and brightness") = []
{
    auto measure = [](float velocity)
    {
        auto stage = Stage {};
        stage.engine.strikeStone(2, velocity, ahead);
        stage.render(0.5);
        return std::pair {stage.clip.rms(0.0, 0.5),
                          spectralCentroid(stage.clip.mono(0.0, 0.1), 48000.0)};
    };

    auto [softLevel, softCentroid] = measure(0.25f);
    auto [hardLevel, hardCentroid] = measure(1.f);
    std::printf("strike at 0.25 and 1: centroid %.0f and %.0f Hz, %.1f dB apart\n",
                softCentroid,
                hardCentroid,
                toDecibels(hardLevel / softLevel));
    check(hardLevel > 2.f * softLevel);
    check(hardCentroid > 1.3 * softCentroid);
};

auto tOnset = test("Audio/a called note swells") = []
{
    auto strike =
        onsetTime([](Engine& e) { e.strikeStone(1, 0.8f, ahead); }, 1);
    auto sing = onsetTime([](Engine& e) { e.singStone(1, 0.8f, ahead); }, 1);
    std::printf("onset to 90%%: strike %.0f ms, sing %.0f ms\n",
                strike * 1000.0,
                sing * 1000.0);
    check(strike < 0.015);
    check(sing > 0.1 && sing < 0.4);

    auto stage = Stage {};
    stage.engine.singStone(3, 0.8f, ahead);
    stage.render(2.0);
    auto found = strongestNear(stage.clip.mono(0.2, 1.8), 440.0, 0.03, 48000.0);
    check(std::abs(found / 440.0 - 1.0) < 0.01);
};

auto tHush = test("Audio/hush silences the stones") = []
{
    auto stage = Stage {};
    stage.engine.strikeStone(0, 1.f, ahead);
    stage.engine.singStone(1, 1.f, ahead);
    stage.render(1.0);
    auto envelope = stage.engine.levels().stones;
    stage.engine.hush();
    stage.render(0.6);
    auto after = stage.engine.levels().stones;

    auto drop = toDecibels(stage.clip.rms(1.4, 1.5) / stage.clip.rms(0.9, 1.0));
    std::printf("hush: %.0f dB after 0.4 s\n", drop);
    check(drop < -40.f);
    check(after[0] < 0.01f * envelope[0]);
    check(after[1] < 0.01f * envelope[1]);

    stage.engine.strikeStone(0, 1.f, ahead);
    stage.render(0.5);
    check(stage.clip.rms(1.6, 2.1) > 0.02f);
};

auto tPanning = test("Audio/panning follows the listener") = []
{
    auto balance = [](Vec3 forward)
    {
        auto stage = Stage {};
        auto listener = Listener {};
        listener.position = {0.f, 1.5f, 0.f};
        listener.forward = forward;
        stage.engine.setListener(listener);
        stage.engine.strikeStone(3, 0.8f, {6.f, 1.5f, 0.f});
        stage.render(0.12);
        return toDecibels(stage.clip.rightRms(0.0, 0.12)
                          / stage.clip.leftRms(0.0, 0.12));
    };

    // East is on the right when facing north.
    check(balance({0.f, 0.f, -1.f}) > 6.f);
    check(balance({0.f, 0.f, 1.f}) < -6.f);
    check(std::abs(balance({1.f, 0.f, 0.f})) < 3.f);
};

auto tDistance = test("Audio/distance takes level and brightness") = []
{
    auto measure = [](float distance)
    {
        auto stage = Stage {};
        stage.engine.strikeStone(2, 1.f, {0.f, 1.5f, 18.f - distance});
        stage.render(0.1);
        return std::pair {stage.clip.rms(0.0, 0.1),
                          spectralCentroid(stage.clip.mono(0.0, 0.1), 48000.0)};
    };

    auto [nearLevel, nearCentroid] = measure(4.f);
    auto [farLevel, farCentroid] = measure(24.f);
    check(farLevel < 0.4f * nearLevel);
    check(farLevel > 0.05f * nearLevel);
    check(farCentroid < 0.8 * nearCentroid);
};

auto tStress = test("Audio/a storm of events stays under full scale") = []
{
    auto stage = Stage {};
    auto events = everyEvent();

    for (auto round = 0; round < 25; ++round)
    {
        for (auto& event: events)
            event.send(stage.engine);

        stage.render(0.05);
    }

    // More than the queue holds, and stones that do not exist.
    for (auto i = 0; i < 3000; ++i)
        stage.engine.strikeStone(i % 7 - 1, 1.f, ahead);

    stage.render(1.0);
    std::printf("storm peak %.3f\n", stage.clip.peak());
    check(stage.clip.isFinite());
    check(stage.clip.peak() < 1.f);
};

auto tLevels = test("Audio/levels follow their stone") = []
{
    auto stage = Stage {};
    stage.engine.strikeStone(3, 1.f, ahead);
    stage.render(0.05);
    auto struck = stage.engine.levels();
    stage.render(2.0);
    auto later = stage.engine.levels();
    stage.render(12.0);
    auto silent = stage.engine.levels();

    check(struck.stones[3] > 0.7f);
    check(struck.stones[0] == 0.f);
    check(struck.rms > 0.02f);
    check(struck.mid > later.mid);
    check(later.stones[3] < 0.3f && later.stones[3] > 0.01f);
    check(silent.stones[3] == 0.f);
    check(silent.rms < 1e-4f);

    stage.engine.heartNote(1.f);
    stage.render(0.6);
    check(stage.engine.levels().heart > 0.5f);
    std::printf("full strike: envelope %.2f, 2 s later %.3f, heart %.2f\n",
                struck.stones[3],
                later.stones[3],
                stage.engine.levels().heart);
};

auto tRestrike = test("Audio/restrikes and stolen voices do not click") = []
{
    // A click is a jump the signal's own slope cannot explain.
    auto steepest = [](const Clip& clip, double from, double to)
    {
        auto samples = clip.mono(from, to);
        auto highest = 0.f;

        for (auto i = std::size_t {2}; i < samples.size(); ++i)
            highest = std::max(highest,
                               std::abs(samples[i] - 2.f * samples[i - 1]
                                        + samples[i - 2]));

        return highest;
    };

    auto stage = Stage {};
    stage.engine.strikeStone(0, 0.6f, ahead);
    stage.render(0.5);
    stage.engine.strikeStone(0, 0.6f, ahead);
    stage.render(0.5);
    auto first = steepest(stage.clip, 0.0, 0.5);
    auto second = steepest(stage.clip, 0.5, 1.0);
    check(second < 1.6f * first);
    check(stage.clip.rms(0.6, 1.0) > stage.clip.rms(0.1, 0.5));
};

auto tRepeats = test("Audio/repeated steps differ, repeated runs do not") = []
{
    auto run = []
    {
        auto stage = Stage {};

        for (auto& event: everyEvent())
        {
            event.send(stage.engine);
            stage.render(0.1);
        }

        return std::move(stage.clip);
    };

    auto first = run();
    auto second = run();
    check(first.left == second.left && first.right == second.right);

    auto stage = Stage {};
    stage.engine.footstep(Surface::Stone, 0.7f, ahead);
    stage.render(3.0);
    stage.engine.footstep(Surface::Stone, 0.7f, ahead);
    stage.render(3.0);
    auto a = stage.clip.mono(0.0, 0.1);
    auto b = stage.clip.mono(3.0, 3.1);
    auto product = 0.0;

    for (auto i = std::size_t {0}; i < a.size(); ++i)
        product += static_cast<double>(a[i]) * b[i];

    auto power = stage.clip.rms(0.0, 0.1) * stage.clip.rms(3.0, 3.1);
    check(product / static_cast<double>(a.size()) < 0.9 * power);
};

auto tSource = test("Audio/a source is mixed in and cannot break the output") = []
{
    auto source = ToneSource {};
    auto stage = Stage {48000.0, 256, &source};
    check(source.largest == 256);
    stage.render(0.5);
    check(std::abs(stage.clip.rms(0.1, 0.5) - 0.1414f) < 0.01f);

    source.broken = true;
    stage.render(0.5);
    check(stage.clip.isFinite());
    check(stage.clip.rms(0.6, 1.0) > 0.1f);

    stage.engine.setMasterGain(0.f);
    stage.render(0.5);
    check(stage.clip.rms(1.3, 1.5) < 1e-4f);
};

auto tWading = test("Audio/wading follows its speed and stops by itself") = []
{
    auto stage = Stage {};

    auto wadeFor = [&](float speed)
    {
        for (auto i = 0; i < 20; ++i)
        {
            stage.engine.wade(speed, ahead);
            stage.render(0.1);
        }
    };

    wadeFor(0.3f);
    wadeFor(1.f);
    stage.render(3.0);

    auto slow = toDecibels(stage.clip.rms(0.5, 2.0));
    auto fast = toDecibels(stage.clip.rms(2.5, 4.0));
    auto after = toDecibels(stage.clip.rms(6.5, 7.0));
    std::printf("wading %.1f dB, %.1f dB at a run, %.1f dB after\n",
                static_cast<double>(slow),
                static_cast<double>(fast),
                static_cast<double>(after));
    check(fast > slow + 6.f);
    check(fast < -26.f);

    // What is left by then is the bowl's reverb.
    check(after < fast - 35.f);
};

auto tSilent = test("Audio/events without a stream are ignored") = []
{
    auto engine = Engine {};
    engine.strikeStone(0, 1.f, ahead);
    engine.update();
    check(!engine.isRunning());
    check(engine.levels().rms == 0.f);
};

auto tCost = test("Audio/cost") = []
{
    auto stage = Stage {48000.0, 512};
    stage.engine.strikeStone(0, 1.f, ahead);
    stage.render(20.0);
    check(stage.clip.rms(19.0, 20.0) < 1e-5f);
    auto idle = microsecondsPerBlock(stage);

    for (auto i = 0; i < numStones; ++i)
    {
        stage.engine.strikeStone(i, 1.f, ahead);
        stage.engine.singStone(i, 1.f, ahead);
        stage.engine.impact(Body::Chime, static_cast<float>(i) * 0.25f, 1.f, ahead);
    }

    stage.engine.heartNote(1.f);
    stage.engine.cue(Cue::RoundComplete);
    stage.render(0.2);
    auto busy = microsecondsPerBlock(stage);
    std::printf("512 samples: idle %.1f us, 20 ringing voices %.1f us (of 10667)\n",
                idle,
                busy);
    check(idle < 200.0);
    check(busy < 2500.0);
};
} // namespace
