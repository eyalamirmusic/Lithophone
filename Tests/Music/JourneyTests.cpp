#include "Analysis.h"

#include <NanoTest/NanoTest.h>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>

using namespace nano;
using namespace Litho::Music;
using namespace Litho::Music::Testing;

namespace
{
template <typename T>
void put(std::ofstream& file, T value)
{
    file.write(reinterpret_cast<const char*>(&value), sizeof(value));
}

void writeWav(const Take& take, const char* path)
{
    auto file = std::ofstream(path, std::ios::binary);
    auto bytes = (std::uint32_t) (take.size() * 4);

    file.write("RIFF", 4);
    put(file, bytes + 36u);
    file.write("WAVEfmt ", 8);
    put(file, std::uint32_t {16});
    put(file, std::uint16_t {1});
    put(file, std::uint16_t {2});
    put(file, (std::uint32_t) sampleRate);
    put(file, (std::uint32_t) sampleRate * 4u);
    put(file, std::uint16_t {4});
    put(file, std::uint16_t {16});
    file.write("data", 4);
    put(file, bytes);

    for (auto i = std::size_t {0}; i < take.size(); ++i)
    {
        put(file, (std::int16_t) std::lround(take.left[i] * 32767.f));
        put(file, (std::int16_t) std::lround(take.right[i] * 32767.f));
    }
}

Take renderJourney()
{
    auto score = Score {1};
    auto take = Take {};
    auto dawn = 0.f;

    for (auto tick = 0; tick < 900; ++tick)
    {
        auto time = tick / 10;
        auto target = time >= 60   ? 1.f
                      : time >= 40 ? 0.66f
                      : time >= 20 ? 0.33f
                                   : 0.f;
        dawn += (target - dawn) * 0.03f;
        score.setDawn(dawn);

        if (tick == 200)
            score.roundComplete(1);
        else if (tick == 400)
            score.roundComplete(2);
        else if (tick == 600)
            score.finale();

        // Each round: the Heart calls, then the stones are struck.
        if (time < 60)
        {
            score.setCalling(time % 20 >= 6 && time % 20 < 10);

            if (time % 20 >= 11 && time % 20 < 17 && tick % 13 == 0)
                score.noteStruck((tick / 13) % 5);
        }

        renderInto(take, score, 0.1);
    }

    return take;
}
} // namespace

// Set LITHO_MUSIC_WAV to a path to keep the recording.
auto tJourney = test("Music/the journey from night to sunrise") = []
{
    auto take = renderJourney();

    if (const auto* path = std::getenv("LITHO_MUSIC_WAV"))
        writeWav(take, path);

    std::printf("window  peak dB  rms dB  centroid Hz  correlation  jump"
                "   dB <160  <600   <2k  <10k\n");

    for (auto start = 0; start < 90; start += 10)
    {
        auto window = slice(take, start, start + 10);
        auto spectrum = Spectrum(window);
        auto band = [&](double low, double high)
        { return 10.0 * std::log10(spectrum.band(low, high) + 1.0e-20); };

        std::printf("%2d-%2d   %6.1f  %6.1f  %8.0f     %6.2f      %.3f"
                    "  %5.1f %5.1f %5.1f %5.1f\n",
                    start,
                    start + 10,
                    decibels(peak(window)),
                    decibels(rms(window)),
                    spectrum.centroid(),
                    correlation(window),
                    largestJump(window),
                    band(20, 160),
                    band(160, 600),
                    band(600, 2000),
                    band(2000, 10000));
    }

    check(isFinite(take));

    auto night = slice(take, 0, 20);
    auto finale = slice(take, 62, 80);
    check(decibels(peak(slice(take, 0, 60))) < -11.0);
    check(decibels(peak(finale)) < -5.0);
    check(decibels(peak(finale)) > -12.0);
    check(rms(finale) > 2.0 * rms(night));
    check(correlation(night) < 0.95 && correlation(finale) < 0.95);
    check(correlation(night) > 0.0 && correlation(finale) > 0.0);
};

auto tCost = test("Music/cost") = []
{
    constexpr auto blocks = 1500;

    for (auto layers = 0; layers <= 3; ++layers)
    {
        auto score = Score {2};
        score.setLayers(layers);
        score.setDawn((float) layers / 3.f);
        renderTake(score, 8.0);

        auto left = std::vector<float>(512);
        auto right = std::vector<float>(512);
        auto start = std::chrono::steady_clock::now();
        auto worst = 0.0;

        for (auto i = 0; i < blocks; ++i)
        {
            auto blockStart = std::chrono::steady_clock::now();
            score.render(left.data(), right.data(), 512);
            auto elapsed = std::chrono::steady_clock::now() - blockStart;
            worst = std::max(
                worst, std::chrono::duration<double, std::micro>(elapsed).count());
        }

        auto elapsed = std::chrono::steady_clock::now() - start;
        auto mean =
            std::chrono::duration<double, std::micro>(elapsed).count() / blocks;
        std::printf(
            "layer %d: %.1f us per 512 samples (worst %.1f)\n", layers, mean, worst);
        check(mean < 5000.0);
    }
};
