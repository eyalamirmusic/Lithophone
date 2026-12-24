#include "EffectsDirectorTiming.h"

#include <eacp/Core/Utils/Console.h>
#include <eacp/Core/Utils/Format.h>
#include <eacp/GPU/GPU.h>

#include <algorithm>
#include <utility>
#include <vector>

namespace Litho
{
namespace
{
constexpr auto skippedFrames = 8;
constexpr auto shownPasses = (std::size_t) 16;
} // namespace

void FrameTiming::add(double updateMilliseconds, double renderMilliseconds)
{
    if (frames++ < skippedFrames)
        return;

    update += updateMilliseconds;
    render += renderMilliseconds;

    // The GPU reports a few frames late, so a frame may show up twice.
    const auto& timings = eacp::GPU::Device::shared().lastFrameTimings();
    auto reported = (std::uint64_t) timings.frameIndex;

    if (reported == lastGpuFrame)
        return;

    lastGpuFrame = reported;
    gpuTotal += timings.milliseconds;
    gpu.add(timings.milliseconds);

    auto labelled = std::map<std::string, double> {};

    for (const auto& pass: timings.passes)
        labelled[pass.label] += pass.milliseconds;

    for (const auto& [label, milliseconds]: labelled)
        passes[label].add(milliseconds);
}

void FrameTiming::addSize(const eacp::Graphics::Point& pixels, float sceneScale)
{
    if (frames > 1 && sceneScale != scale)
        ++scaleChanges;

    size = pixels;
    scale = sceneScale;
}

void FrameTiming::print() const
{
    eacp::Console::print(eacp::Strings::format(
        "timing: drawable {:.0f}x{:.0f}, scene scale {:.2f} after {} changes",
        size.x,
        size.y,
        scale,
        scaleChanges));

    auto counted = frames - skippedFrames;

    if (counted <= 0 || gpu.isEmpty())
    {
        eacp::Console::print("timing: too few frames drawn");
        return;
    }

    eacp::Console::print(eacp::Strings::format(
        "timing: cpu {:.2f} ms simulating + {:.2f} ms drawing, gpu {:.2f} ms "
        "(average of {} frames; gpu median {:.2f}, least {:.2f}, p95 {:.2f}, "
        "most {:.2f})",
        update / counted,
        render / counted,
        gpuTotal / gpu.size(),
        counted,
        gpu.median(),
        gpu.minimum(),
        gpu.percentile(0.95),
        gpu.maximum()));

    auto costliest = std::vector<std::pair<std::string, eacp::Time::Samples>> {
        passes.begin(), passes.end()};
    std::ranges::sort(costliest,
                      [](const auto& a, const auto& b)
                      { return a.second.median() > b.second.median(); });

    if (costliest.size() > shownPasses)
        costliest.resize(shownPasses);

    for (const auto& [label, samples]: costliest)
        eacp::Console::print(
            eacp::Strings::format("  {:<28} median {:5.2f}  least {:5.2f}  "
                                  "most {:5.2f}",
                                  label,
                                  samples.median(),
                                  samples.minimum(),
                                  samples.maximum()));
}
} // namespace Litho
