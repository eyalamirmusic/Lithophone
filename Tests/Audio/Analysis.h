#pragma once

#include <litho_Audio/Engine.h>

#include <string>
#include <vector>

namespace Litho::Audio::Testing
{
struct Clip
{
    float peak() const;
    float rms(double from, double to) const;
    float leftRms(double from, double to) const;
    float rightRms(double from, double to) const;
    bool isFinite() const;

    std::vector<float> mono(double from, double to) const;

    std::vector<float> left;
    std::vector<float> right;
    double sampleRate = 48000.0;
};

// Drives an engine that has no device.
class Stage
{
public:
    explicit Stage(double sampleRateToUse = 48000.0,
                   int blockSizeToUse = 256,
                   Source* source = nullptr,
                   const Settings& settings = {});

    // Appends to the clip.
    void render(double seconds);

    Engine engine;
    Clip clip;

private:
    int blockSize;
};

float toDecibels(float gain);

// The magnitude of one frequency, Hann windowed.
double magnitudeAt(const std::vector<float>& samples, double hertz, double sampleRate);

// The strongest frequency within `spread` (a ratio) of `hertz`.
double strongestNear(const std::vector<float>& samples,
                     double hertz,
                     double spread,
                     double sampleRate);

double spectralCentroid(const std::vector<float>& samples, double sampleRate);

bool writeWav(const Clip& clip, const std::string& path);
} // namespace Litho::Audio::Testing
