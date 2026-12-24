#include "Analysis.h"

#include <NanoTest/NanoTest.h>

#include <cstdio>
#include <limits>
#include <random>

using namespace nano;
using namespace Litho::Music;
using namespace Litho::Music::Testing;

namespace
{
struct Settled
{
    Settled(int layers, float dawn, double seconds = 27.2)
    {
        score.setLayers(layers);
        score.setDawn(dawn);
        renderTake(score, 6.8);
        take = renderTake(score, seconds);
    }

    Score score {7};
    Take take;
};

double bandDecibels(const Take& take, double low, double high)
{
    return 10.0 * std::log10(Spectrum(take).band(low, high) + 1.0e-20);
}
} // namespace

auto tLevels = test("Music/every layer is finite and under its peak level") = []
{
    for (auto layers = 0; layers <= 3; ++layers)
    {
        auto settled = Settled(layers, (float) layers / 3.f);
        auto highest = decibels(peak(settled.take));

        check(isFinite(settled.take));
        check(highest < (layers == 3 ? -6.0 : -11.0));
        check(highest > -30.0);
    }
};

auto tLayersAdd = test("Music/each layer adds its own band") = []
{
    auto night = Settled(0, 0.f).take;
    auto plucked = Settled(1, 0.f).take;
    auto chords = Settled(2, 0.f).take;
    auto bloom = Settled(3, 0.f).take;

    check(bandDecibels(plucked, 300, 1200) > bandDecibels(night, 300, 1200) + 6.0);
    check(bandDecibels(chords, 120, 600) > bandDecibels(plucked, 120, 600) + 2.0);
    check(bandDecibels(chords, 50, 100) > bandDecibels(plucked, 50, 100) + 1.0);
    check(bandDecibels(bloom, 1200, 3000) > bandDecibels(chords, 1200, 3000) + 6.0);
};

auto tCrickets = test("Music/crickets fall as dawn rises") = []
{
    auto cricketBand = [](float dawn)
    { return bandDecibels(Settled(0, dawn).take, 5180.0, 5360.0); };

    auto night = cricketBand(0.f);
    check(cricketBand(0.4f) < night + 0.5);
    check(cricketBand(1.f) < night - 6.0);
};

auto tBirds = test("Music/birds rise with dawn") = []
{
    auto birdBand = [](float dawn)
    { return bandDecibels(Settled(0, dawn).take, 1700.0, 3600.0); };

    auto night = birdBand(0.3f);
    auto rays = birdBand(0.66f);
    auto sunrise = birdBand(1.f);
    std::printf("birds: %.1f, %.1f, %.1f dB\n", night, rays, sunrise);
    check(rays > night + 3.0);
    check(sunrise > night + 6.0);
};

auto tCalling = test("Music/calling thins the melody") = []
{
    for (auto layers = 1; layers <= 3; ++layers)
    {
        auto free = Settled(layers, 0.33f);
        auto open = bandDecibels(free.take, 350.0, 1600.0);

        free.score.setCalling(true);
        renderTake(free.score, 3.4);
        auto thinned = bandDecibels(renderTake(free.score, 13.6), 350.0, 1600.0);
        check(thinned < open - 5.0);
    }
};

auto tClock = test("Music/beats count the samples rendered") = []
{
    auto score = Score {3};
    score.prepare(44100.0, 512);
    check(score.beats() == 0.0);

    auto random = std::mt19937 {5};
    auto left = std::vector<float>(2048);
    auto right = std::vector<float>(2048);
    auto total = 0LL;
    auto exact = true;

    for (auto i = 0; i < 2000; ++i)
    {
        auto count = (int) (random() % 2049);
        auto before = score.beats();
        score.render(left.data(), right.data(), count);
        total += count;
        exact = exact && score.beats() >= before
                && score.beats() == (double) total / (44100.0 * 0.85);

        if (i == 700)
            score.reset();
    }

    check(exact);
};

auto tDeterministic = test("Music/the same script renders the same samples") = []
{
    auto play = [](int blockSize)
    {
        auto score = Score {11};
        auto take = Take {};
        score.roundComplete(1);
        renderInto(take, score, 6.0, blockSize);
        score.noteStruck(2);
        score.setDawn(0.6f);
        score.roundComplete(2);
        renderInto(take, score, 8.0, blockSize);
        score.wrong();
        score.finale();
        renderInto(take, score, 10.0, blockSize);
        return take;
    };

    // Both sizes put the changes on the module's own block boundaries.
    auto reference = play(512);
    auto again = play(512);
    auto split = play(160);

    check(reference.left == again.left && reference.right == again.right);
    check(reference.left == split.left && reference.right == split.right);
};

auto tSeeds = test("Music/seeds give different performances") = []
{
    auto one = Score {1};
    auto two = Score {2};
    check(renderTake(one, 2.0).left != renderTake(two, 2.0).left);
};

auto tQuantized = test("Music/layers wait for the bar line") = []
{
    auto changed = Score {5};
    auto still = Score {5};
    auto first = renderTake(changed, 1.0);
    renderTake(still, 1.0);
    changed.setLayers(1);

    auto beforeBar = 4 * Score::beatSeconds - 1.0 - 0.01;
    check(renderTake(changed, beforeBar).left == renderTake(still, beforeBar).left);
    check(renderTake(changed, 0.5).left != renderTake(still, 0.5).left);
};

auto tArrival = test("Music/a completed round lands on a bar line") = []
{
    for (auto start: {0.0, 0.5, 2.6, 3.0, 3.39})
    {
        auto score = Score {5};
        renderTake(score, start);
        auto now = score.beats();
        score.finale();
        renderTake(score, 0.02);
        auto arrival = score.arrivalBeat();
        check(std::fmod(arrival, 4.0) == 0.0);
        check(arrival - now >= 0.95 && arrival - now <= 5.05);
    }
};

auto tClicks = test("Music/layer changes do not click") = []
{
    for (auto to = 0; to <= 3; ++to)
    {
        for (auto from = 0; from <= 3; ++from)
        {
            auto score = Score {9};
            score.setLayers(from);
            auto before = renderTake(score, 13.0);
            score.setLayers(to);
            auto change = renderTake(score, 5.0);
            auto after = renderTake(score, 13.6);
            auto usual =
                std::max(largestJump(slice(before, 5.0, 13.0)), largestJump(after));
            check(largestJump(change) < 1.8 * usual + 0.004);
            check(largestJump(change) < 0.08);
        }
    }
};

auto tReset = test("Music/reset fades back to the first night") = []
{
    auto score = Score {4};
    auto take = Take {};
    score.finale();
    score.setDawn(1.f);
    renderInto(take, score, 15.0);
    score.reset();
    renderInto(take, score, 20.0);

    check(largestJump(slice(take, 15.0, 17.0)) < 0.08);
    auto bloom = rms(slice(take, 8.0, 15.0));
    auto night = rms(slice(take, 20.0, 35.0));
    check(decibels(night) < decibels(bloom) - 6.0);
    check(bandDecibels(slice(take, 20.0, 35.0), 1700.0, 3600.0)
          < bandDecibels(slice(take, 8.0, 15.0), 1700.0, 3600.0) - 15.0);
};

auto tWrong = test("Music/a wrong note dips and recovers") = []
{
    auto settled = Settled(2, 0.5f, 3.0);
    settled.score.wrong();
    renderTake(settled.score, 0.25);
    auto dipped = bandDecibels(renderTake(settled.score, 0.3), 700.0, 3000.0);
    renderTake(settled.score, 1.5);
    auto recovered = bandDecibels(renderTake(settled.score, 6.0), 700.0, 3000.0);
    check(dipped < recovered - 5.0);
};

auto tAnswer = test("Music/a struck stone is answered") = []
{
    for (auto stone = 0; stone < 5; ++stone)
    {
        auto struck = Score {6};
        auto quiet = Score {6};
        renderTake(struck, 5.0);
        renderTake(quiet, 5.0);
        struck.noteStruck(stone);
        auto answered = bandDecibels(renderTake(struck, 2.0), 350.0, 1100.0);
        auto unanswered = bandDecibels(renderTake(quiet, 2.0), 350.0, 1100.0);
        std::printf("answer to stone %d: %+.1f dB\n", stone, answered - unanswered);
        check(answered > unanswered + 3.0);
    }
};

auto tAbuse = test("Music/random control changes stay bounded") = []
{
    for (auto rate: {22050.0, 44100.0, 96000.0, 192000.0})
    {
        auto score = Score {13};
        score.prepare(rate, 1024);
        auto random = std::mt19937 {21};
        auto take = Take {};

        for (auto i = 0; i < 3000; ++i)
        {
            switch (random() % 10)
            {
                case 0:
                    score.setDawn((float) (random() % 300) / 100.f - 1.f);
                    break;
                case 1:
                    score.setDawn(std::numeric_limits<float>::quiet_NaN());
                    break;
                case 2:
                    score.setLayers((int) (random() % 9) - 2);
                    break;
                case 3:
                    score.setCalling(random() % 2 == 0);
                    break;
                case 4:
                    score.roundComplete((int) (random() % 6) - 1);
                    break;
                case 5:
                    score.wrong();
                    break;
                case 6:
                    score.finale();
                    break;
                case 7:
                    if (random() % 40 == 0)
                        score.reset();
                    break;
                default:
                    for (auto n = 0; n < 5; ++n)
                        score.noteStruck((int) (random() % 9) - 2);
                    break;
            }

            renderInto(take, score, (double) (random() % 1024) / sampleRate);
        }

        check(isFinite(take));
        check(peak(take) < 0.951);
        check(largestJump(take) < 0.35);
    }
};
