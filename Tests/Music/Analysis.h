#pragma once

#include <litho_Music/Score.h>

#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

namespace Litho::Music::Testing
{
constexpr auto sampleRate = 48000.0;

struct Take
{
    std::size_t size() const { return left.size(); }

    std::vector<float> left;
    std::vector<float> right;
};

inline int samplesIn(double seconds)
{
    return (int) std::lround(seconds * sampleRate);
}

inline void renderInto(Take& take, Score& score, double seconds, int blockSize = 512)
{
    for (auto left = samplesIn(seconds); left > 0;)
    {
        auto count = std::min(left, blockSize);
        auto start = take.size();
        take.left.resize(start + (std::size_t) count);
        take.right.resize(start + (std::size_t) count);
        score.render(take.left.data() + start, take.right.data() + start, count);
        left -= count;
    }
}

inline Take renderTake(Score& score, double seconds, int blockSize = 512)
{
    auto take = Take {};
    renderInto(take, score, seconds, blockSize);
    return take;
}

inline Take slice(const Take& take, double from, double to)
{
    auto start = samplesIn(from);
    auto end = std::min(samplesIn(to), (int) take.size());
    return {{take.left.begin() + start, take.left.begin() + end},
            {take.right.begin() + start, take.right.begin() + end}};
}

inline bool isFinite(const Take& take)
{
    auto good = [](float value) { return std::abs(value) <= 1000.f; };
    return std::all_of(take.left.begin(), take.left.end(), good)
           && std::all_of(take.right.begin(), take.right.end(), good);
}

inline double peak(const Take& take)
{
    auto highest = 0.f;

    for (auto i = std::size_t {0}; i < take.size(); ++i)
        highest =
            std::max({highest, std::abs(take.left[i]), std::abs(take.right[i])});

    return highest;
}

inline double rms(const Take& take)
{
    auto sum = 0.0;

    for (auto i = std::size_t {0}; i < take.size(); ++i)
        sum += (double) take.left[i] * take.left[i]
               + (double) take.right[i] * take.right[i];

    return std::sqrt(sum / (2.0 * (double) std::max(take.size(), std::size_t {1})));
}

inline double decibels(double gain)
{
    return 20.0 * std::log10(std::max(gain, 1.0e-9));
}

inline double correlation(const Take& take)
{
    auto both = 0.0;
    auto left = 0.0;
    auto right = 0.0;

    for (auto i = std::size_t {0}; i < take.size(); ++i)
    {
        both += (double) take.left[i] * take.right[i];
        left += (double) take.left[i] * take.left[i];
        right += (double) take.right[i] * take.right[i];
    }

    return both / std::sqrt(left * right + 1.0e-20);
}

inline double largestJump(const Take& take)
{
    auto largest = 0.f;

    for (auto i = std::size_t {1}; i < take.size(); ++i)
        largest = std::max({largest,
                            std::abs(take.left[i] - take.left[i - 1]),
                            std::abs(take.right[i] - take.right[i - 1])});

    return largest;
}

// Mean power per bin of the left and right channels, Hann windowed.
class Spectrum
{
public:
    explicit Spectrum(const Take& take)
        : power(size / 2, 0.0)
    {
        for (auto start = std::size_t {0}; start + size <= take.size();
             start += size / 2)
        {
            accumulate(take.left.data() + start);
            accumulate(take.right.data() + start);
        }

        for (auto& value: power)
            value /= std::max(1, frames);
    }

    double band(double low, double high) const
    {
        auto sum = 0.0;

        for (auto i = std::size_t {1}; i < power.size(); ++i)
            if (auto hz = frequency(i); hz >= low && hz < high)
                sum += power[i];

        return sum;
    }

    double centroid() const
    {
        auto weighted = 0.0;

        for (auto i = std::size_t {1}; i < power.size(); ++i)
            weighted += frequency(i) * power[i];

        return weighted / (band(0.0, sampleRate) + 1.0e-20);
    }

private:
    static constexpr auto size = std::size_t {8192};

    static double frequency(std::size_t bin)
    {
        return (double) bin * sampleRate / (double) size;
    }

    static void transform(std::vector<std::complex<double>>& values)
    {
        for (auto i = std::size_t {1}, j = std::size_t {0}; i < size; ++i)
        {
            auto bit = size >> 1;

            for (; j & bit; bit >>= 1)
                j ^= bit;

            j ^= bit;

            if (i < j)
                std::swap(values[i], values[j]);
        }

        for (auto length = std::size_t {2}; length <= size; length *= 2)
        {
            auto step = std::polar(1.0, -2.0 * 3.141592653589793 / (double) length);

            for (auto start = std::size_t {0}; start < size; start += length)
            {
                auto twiddle = std::complex<double> {1.0};

                for (auto i = start; i < start + length / 2; ++i)
                {
                    auto odd = values[i + length / 2] * twiddle;
                    values[i + length / 2] = values[i] - odd;
                    values[i] += odd;
                    twiddle *= step;
                }
            }
        }
    }

    void accumulate(const float* samples)
    {
        auto values = std::vector<std::complex<double>>(size);

        for (auto i = std::size_t {0}; i < size; ++i)
        {
            auto turns = (double) i / (double) size;
            auto window = 0.5 - 0.5 * std::cos(2.0 * 3.141592653589793 * turns);
            values[i] = window * samples[i] * 4.0 / (double) size;
        }

        transform(values);

        for (auto i = std::size_t {0}; i < power.size(); ++i)
            power[i] += std::norm(values[i]);

        ++frames;
    }

    std::vector<double> power;
    int frames = 0;
};
} // namespace Litho::Music::Testing
