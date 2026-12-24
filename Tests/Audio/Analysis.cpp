#include "Analysis.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <fstream>
#include <numbers>

namespace Litho::Audio::Testing
{
namespace
{
constexpr auto pi = std::numbers::pi;

struct Range
{
    std::size_t begin, end;
};

Range rangeOf(const Clip& clip, double from, double to)
{
    auto size = clip.left.size();
    auto at = [&](double seconds)
    { return std::min(static_cast<std::size_t>(seconds * clip.sampleRate), size); };
    return {at(from), at(to)};
}

float rmsOf(const std::vector<float>& samples, Range range)
{
    auto sum = 0.0;

    for (auto i = range.begin; i < range.end; ++i)
        sum += static_cast<double>(samples[i]) * samples[i];

    auto count = std::max<std::size_t>(range.end - range.begin, 1);
    return static_cast<float>(std::sqrt(sum / static_cast<double>(count)));
}

void transform(std::vector<std::complex<double>>& data)
{
    auto size = data.size();

    for (auto i = std::size_t {1}, j = std::size_t {0}; i < size; ++i)
    {
        auto bit = size >> 1;

        for (; (j & bit) != 0; bit >>= 1)
            j ^= bit;

        j ^= bit;

        if (i < j)
            std::swap(data[i], data[j]);
    }

    for (auto length = std::size_t {2}; length <= size; length *= 2)
    {
        auto turn = std::polar(1.0, -2.0 * pi / static_cast<double>(length));

        for (auto start = std::size_t {0}; start < size; start += length)
        {
            auto twiddle = std::complex<double> {1.0};

            for (auto i = start; i < start + length / 2; ++i)
            {
                auto even = data[i];
                auto odd = data[i + length / 2] * twiddle;
                data[i] = even + odd;
                data[i + length / 2] = even - odd;
                twiddle *= turn;
            }
        }
    }
}

void append(std::ofstream& file, std::uint32_t value, int numBytes)
{
    for (auto i = 0; i < numBytes; ++i)
        file.put(static_cast<char>((value >> (8 * i)) & 0xff));
}
} // namespace

float Clip::peak() const
{
    auto highest = 0.f;

    for (auto* channel: {&left, &right})
        for (auto sample: *channel)
            highest = std::max(highest, std::abs(sample));

    return highest;
}

float Clip::leftRms(double from, double to) const
{
    return rmsOf(left, rangeOf(*this, from, to));
}

float Clip::rightRms(double from, double to) const
{
    return rmsOf(right, rangeOf(*this, from, to));
}

float Clip::rms(double from, double to) const
{
    auto l = leftRms(from, to);
    auto r = rightRms(from, to);
    return std::sqrt(0.5f * (l * l + r * r));
}

bool Clip::isFinite() const
{
    auto fine = [](float sample) { return std::isfinite(sample); };
    return std::all_of(left.begin(), left.end(), fine)
           && std::all_of(right.begin(), right.end(), fine);
}

std::vector<float> Clip::mono(double from, double to) const
{
    auto range = rangeOf(*this, from, to);
    auto samples = std::vector<float> {};
    samples.reserve(range.end - range.begin);

    for (auto i = range.begin; i < range.end; ++i)
        samples.push_back(0.5f * (left[i] + right[i]));

    return samples;
}

Stage::Stage(double sampleRateToUse,
             int blockSizeToUse,
             Source* source,
             const Settings& settings)
    : engine(settings)
    , blockSize(blockSizeToUse)
{
    clip.sampleRate = sampleRateToUse;
    engine.setSource(source);
    engine.prepareOffline(sampleRateToUse, blockSize);
}

void Stage::render(double seconds)
{
    auto start = clip.left.size();
    auto count = static_cast<std::size_t>(std::lround(seconds * clip.sampleRate));
    clip.left.resize(start + count);
    clip.right.resize(start + count);
    engine.renderOffline(
        clip.left.data() + start, clip.right.data() + start, static_cast<int>(count));
}

float toDecibels(float gain)
{
    return 20.f * std::log10(std::max(gain, 1e-9f));
}

double magnitudeAt(const std::vector<float>& samples, double hertz, double sampleRate)
{
    auto sum = std::complex<double> {};
    auto turn = std::polar(1.0, -2.0 * pi * hertz / sampleRate);
    auto phase = std::complex<double> {1.0};
    auto size = static_cast<double>(samples.size());

    for (auto i = std::size_t {0}; i < samples.size(); ++i)
    {
        auto window = 0.5 - 0.5 * std::cos(2.0 * pi * static_cast<double>(i) / size);
        sum += phase * (window * static_cast<double>(samples[i]));
        phase *= turn;
    }

    return std::abs(sum) / size;
}

double strongestNear(const std::vector<float>& samples,
                     double hertz,
                     double spread,
                     double sampleRate)
{
    constexpr auto steps = 120;
    auto best = 0.0;
    auto found = hertz;

    for (auto i = -steps; i <= steps; ++i)
    {
        auto candidate = hertz * (1.0 + spread * i / steps);
        auto magnitude = magnitudeAt(samples, candidate, sampleRate);

        if (magnitude > best)
        {
            best = magnitude;
            found = candidate;
        }
    }

    return found;
}

double spectralCentroid(const std::vector<float>& samples, double sampleRate)
{
    auto size = std::size_t {1};

    while (size < samples.size())
        size *= 2;

    auto data = std::vector<std::complex<double>>(size);
    auto length = static_cast<double>(samples.size());

    for (auto i = std::size_t {0}; i < samples.size(); ++i)
    {
        // Fades only the end, so the attack counts.
        auto fade = 0.5 + 0.5 * std::cos(pi * static_cast<double>(i) / length);
        data[i] = static_cast<double>(samples[i]) * fade;
    }

    transform(data);

    auto weighted = 0.0;
    auto total = 0.0;

    for (auto bin = std::size_t {1}; bin < size / 2; ++bin)
    {
        auto magnitude = std::abs(data[bin]);
        weighted += magnitude * static_cast<double>(bin);
        total += magnitude;
    }

    return total > 0.0 ? weighted / total * sampleRate / static_cast<double>(size)
                       : 0.0;
}

bool writeWav(const Clip& clip, const std::string& path)
{
    auto file = std::ofstream {path, std::ios::binary};
    auto frames = static_cast<std::uint32_t>(clip.left.size());
    auto rate = static_cast<std::uint32_t>(clip.sampleRate);
    auto dataBytes = frames * 4;

    file << "RIFF";
    append(file, 36 + dataBytes, 4);
    file << "WAVEfmt ";
    append(file, 16, 4);
    append(file, 1, 2);
    append(file, 2, 2);
    append(file, rate, 4);
    append(file, rate * 4, 4);
    append(file, 4, 2);
    append(file, 16, 2);
    file << "data";
    append(file, dataBytes, 4);

    for (auto i = std::size_t {0}; i < clip.left.size(); ++i)
        for (auto sample: {clip.left[i], clip.right[i]})
            append(file,
                   static_cast<std::uint32_t>(std::lround(sample * 32767.f)),
                   2);

    return file.good();
}
} // namespace Litho::Audio::Testing
