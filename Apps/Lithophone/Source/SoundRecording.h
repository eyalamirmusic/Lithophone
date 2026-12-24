#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Litho
{
// Collects stereo sound and writes it as a 16-bit WAV.
class SoundRecording
{
public:
    void append(const float* left, const float* right, int numSamples);

    // False when the file cannot be written.
    bool write(const std::string& path, int sampleRate) const;

private:
    // Interleaved.
    std::vector<std::int16_t> samples;
};
} // namespace Litho
