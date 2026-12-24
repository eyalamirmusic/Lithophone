#pragma once

#include <eacp/Core/Utils/Time.h>
#include <eacp/Graphics/Graphics.h>

#include <cstdint>
#include <map>
#include <string>

namespace Litho
{
// Averages over the frames drawn, leaving out the first, which build pipelines.
class FrameTiming
{
public:
    // What the simulation's steps and the drawing of one frame took on the CPU.
    void add(double updateMilliseconds, double renderMilliseconds);

    // The drawable's pixels and the share of its sides the scene was drawn at.
    void addSize(const eacp::Graphics::Point& pixels, float sceneScale);

    void print() const;

private:
    int frames = 0;
    std::uint64_t lastGpuFrame = 0;
    double update = 0.0;
    double render = 0.0;
    double gpuTotal = 0.0;
    eacp::Time::Samples gpu;

    // Every pass of a label together, frame by frame.
    std::map<std::string, eacp::Time::Samples> passes;

    eacp::Graphics::Point size;
    float scale = 1.f;
    int scaleChanges = 0;
};
} // namespace Litho
