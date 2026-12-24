#include "SoundRecording.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <string_view>

namespace Litho
{
namespace
{
std::int16_t toInt16(float sample)
{
    return (std::int16_t) std::lround(std::clamp(sample, -1.f, 1.f) * 32767.f);
}

// WAV is little-endian whatever the machine is.
void put(std::string& bytes, std::uint32_t value, int numBytes)
{
    for (auto index = 0; index < numBytes; ++index)
        bytes.push_back((char) ((value >> (8 * index)) & 0xffu));
}
} // namespace

void SoundRecording::append(const float* left, const float* right, int numSamples)
{
    for (auto index = 0; index < numSamples; ++index)
    {
        samples.push_back(toInt16(left[index]));
        samples.push_back(toInt16(right[index]));
    }
}

bool SoundRecording::write(const std::string& path, int sampleRate) const
{
    constexpr auto channels = 2u;
    constexpr auto bytesPerFrame = channels * 2u;
    constexpr auto headerAfterSize = 36u;

    auto dataBytes = (std::uint32_t) (samples.size() * 2);
    auto rate = (std::uint32_t) sampleRate;
    auto bytes = std::string {};
    bytes.reserve(samples.size() * 2 + 44);

    bytes += "RIFF";
    put(bytes, headerAfterSize + dataBytes, 4);
    bytes += "WAVEfmt ";
    put(bytes, 16, 4);
    put(bytes, 1, 2);
    put(bytes, channels, 2);
    put(bytes, rate, 4);
    put(bytes, rate * bytesPerFrame, 4);
    put(bytes, bytesPerFrame, 2);
    put(bytes, 16, 2);
    bytes += "data";
    put(bytes, dataBytes, 4);

    for (auto sample: samples)
        put(bytes, (std::uint16_t) sample, 2);

    auto file = std::ofstream {path, std::ios::binary};
    file.write(bytes.data(), (std::streamsize) bytes.size());
    file.close();
    return !file.fail();
}
} // namespace Litho
