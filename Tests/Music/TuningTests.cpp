#include <litho_Music/Harmony.h>
#include <litho_Music/Plucks.h>

#include <NanoTest/NanoTest.h>

#include <complex>
#include <cstdio>

using namespace nano;
using namespace Litho::Music;

namespace
{
std::complex<double> probe(const std::vector<float>& samples,
                           std::size_t start,
                           double hz,
                           double rate)
{
    constexpr auto size = std::size_t {8192};
    auto sum = std::complex<double> {};

    for (auto i = start; i < start + size; ++i)
    {
        auto turns = (double) (i - start) / (double) size;
        auto window = 0.5 - 0.5 * std::cos(2.0 * 3.141592653589793 * turns);
        auto angle = -2.0 * 3.141592653589793 * hz * (double) i / rate;
        sum += window * (double) samples[i] * std::polar(1.0, angle);
    }

    return sum;
}

// The error in cents, from how far the phase drifts against the wanted pitch.
double centsOff(const std::vector<float>& samples, double hz, double rate)
{
    constexpr auto start = std::size_t {4096};
    constexpr auto gap = std::size_t {4096};
    auto turn = probe(samples, start + gap, hz, rate)
                * std::conj(probe(samples, start, hz, rate));
    auto drift = std::arg(turn) / (2.0 * 3.141592653589793) * rate / (double) gap;
    return 1200.0 * std::log2((hz + drift) / hz);
}
} // namespace

auto tScale = test("Music/the scale matches the stones") = []
{
    constexpr auto stones = std::array {293.66f, 329.63f, 369.99f, 440.f, 493.88f};

    for (auto i = 0; i < 5; ++i)
        check(std::abs(degreeToHz(firstStoneDegree + i) - stones[(std::size_t) i])
              < 0.02f);
};

auto tTuning = test("Music/plucked strings are in tune") = []
{
    auto worst = 0.0;

    for (auto rate: {44100.0, 48000.0, 96000.0})
    {
        auto timing = Timing {};
        timing.setSampleRate(rate);

        for (auto degree = 5; degree <= 25; ++degree)
        {
            for (auto brightness: {0.2f, 0.7f})
            {
                auto rng = Rng {(std::uint32_t) degree};
                auto voice = PluckVoice {};
                auto hz = degreeToHz(degree);
                voice.prepare(timing);
                voice.start({hz, 1.f, brightness, 0.f, 3.f}, rng);

                auto samples = std::vector<float> {};

                while (samples.size() < 20000)
                {
                    auto block = StereoBlock {};
                    voice.render(block);
                    samples.insert(
                        samples.end(), block.left.begin(), block.left.end());
                }

                auto off = centsOff(samples, hz, rate);
                worst = std::max(worst, std::abs(off));

                // Against a reference 2 cents flat the same string must read sharp,
                // or the measurement itself is broken.
                auto flat = hz * std::exp2(-2.0 / 1200.0);
                check(std::abs(centsOff(samples, flat, rate) - off - 2.0) < 0.2);
            }
        }
    }

    std::printf("worst string tuning error: %.4f cents\n", worst);
    check(worst < 3.0);
};
