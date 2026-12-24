#include "PreviewView.h"

#include <eacp/Core/App/Args.h>
#include <eacp/Core/Utils/Console.h>
#include <eacp/Core/Utils/Files.h>
#include <eacp/Core/Utils/Strings.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <numbers>
#include <sstream>
#include <utility>

namespace Litho::Preview
{
namespace
{
constexpr auto frameSeconds = 1.f / 60.f;

struct CommandLine
{
    std::string out;
    std::string size {"1600x900"};
    int frames = 64;
    float time = 0.f;
    std::string eye;
    std::string target;
    std::optional<float> fov;
    std::string sun;
    bool noRayTracing = false;
    bool dumpTiming = false;
};

// Averages over the frames after the first, which build pipelines.
struct TimingAverage
{
    static constexpr auto skippedFrames = 8;

    void add(double encodeMilliseconds, double wholeMilliseconds)
    {
        if (frames++ < skippedFrames)
            return;

        encode += encodeMilliseconds;
        whole += wholeMilliseconds;

        // The GPU reports a few frames late, so a frame may show up twice.
        const auto& timings = eacp::GPU::Device::shared().lastFrameTimings();

        if (timings.frameIndex == lastGpuFrame)
            return;

        lastGpuFrame = timings.frameIndex;
        gpu += timings.milliseconds;
        ++gpuFrames;
    }

    void print() const
    {
        auto counted = std::max(frames - skippedFrames, 0);

        if (counted == 0)
        {
            eacp::Console::print("timing: needs more than 8 --frames");
            return;
        }

        auto text = std::ostringstream {};
        text << std::fixed << std::setprecision(2) << "timing: cpu encode "
             << encode / counted << " ms, gpu ";

        if (gpuFrames > 0)
            text << gpu / gpuFrames << " ms";
        else
            text << "unknown";

        text << ", whole frame with readback " << whole / counted
             << " ms (average of " << counted << " frames)";
        eacp::Console::print(text.str());
    }

    int frames = 0;
    int gpuFrames = 0;
    std::uint64_t lastGpuFrame = 0;
    double encode = 0.0;
    double whole = 0.0;
    double gpu = 0.0;
};

struct Capture
{
    eacp::FilePath out;
    int width = 0;
    int height = 0;
    int frames = 0;
    float time = 0.f;
    bool dumpTiming = false;
};

std::optional<eacp::Vector<float>>
    parseNumbers(const std::string& text, char delimiter, int count)
{
    auto numbers = eacp::Vector<float> {};

    for (const auto& part: eacp::Strings::split(text, delimiter))
    {
        auto number = eacp::Strings::tryParse<float>(part);

        if (!number)
            return std::nullopt;

        numbers.add(*number);
    }

    if (numbers.size() != count)
        return std::nullopt;

    return numbers;
}

// False where the text is given but is not x,y,z.
bool readPoint(const std::string& text, std::optional<Vec3>& point)
{
    if (text.empty())
        return true;

    auto numbers = parseNumbers(text, ',', 3);

    if (numbers)
        point = Vec3 {(*numbers)[0], (*numbers)[1], (*numbers)[2]};

    return numbers.has_value();
}

bool readSun(const std::string& text, Overrides& overrides)
{
    if (text.empty())
        return true;

    auto numbers = parseNumbers(text, ',', 2);

    if (numbers)
    {
        overrides.sunElevation = (*numbers)[0];
        overrides.sunAzimuth = (*numbers)[1];
    }

    return numbers.has_value();
}

// Adapts within a few frames, as nothing before the capture is seen.
void settleExposureQuickly(RenderOptions& options)
{
    options.autoExposure.brighteningSpeed = 20.f;
    options.autoExposure.darkeningSpeed = 20.f;
    options.autoExposure.deltaSeconds = frameSeconds;
}

// Warm-up frames beyond the simulated time hold it at zero; simulated steps
// beyond the warm-up run without being drawn.
int writeImage(PreviewView& view, const Capture& capture)
{
    if (!eacp::GPU::Device::shared().isValid())
    {
        eacp::Console::print("preview: no GPU device");
        return 1;
    }

    EACPModels::Render::prepareOffscreen(view, capture.width, capture.height);

    auto steps = static_cast<int>(std::lround(capture.time / frameSeconds));
    auto held = std::max(capture.frames - 1 - steps, 0);
    auto firstDrawn = held + steps - (capture.frames - 1);
    auto image = eacp::Graphics::Image {};
    auto timing = TimingAverage {};

    for (auto frame = 0; frame <= held + steps; ++frame)
    {
        auto step = std::max(frame - held, 0);
        view.advance(static_cast<float>(step) * frameSeconds,
                     step > 0 ? frameSeconds : 0.f);

        if (frame < firstDrawn)
            continue;

        auto start = std::chrono::steady_clock::now();
        image = view.renderToImage(1.f);
        auto taken = std::chrono::steady_clock::now() - start;
        timing.add(view.getEncodeMilliseconds(),
                   std::chrono::duration<double, std::milli>(taken).count());
    }

    if (capture.dumpTiming)
        timing.print();

    if (!image.isValid())
    {
        eacp::Console::print("preview: the frame did not read back");
        return 1;
    }

    image.save(capture.out);

    if (!eacp::Files::isFile(capture.out))
    {
        eacp::Console::print("preview: could not write " + capture.out.str());
        return 1;
    }

    eacp::Console::print("preview: wrote " + capture.out.str());
    return 0;
}
} // namespace

Vec3 Sun::toward() const
{
    constexpr auto toRadians = std::numbers::pi_v<float> / 180.f;
    auto elevation = elevationDegrees * toRadians;
    auto azimuth = azimuthDegrees * toRadians;
    return {std::cos(elevation) * std::sin(azimuth),
            std::sin(elevation),
            std::cos(elevation) * std::cos(azimuth)};
}

RenderOptions defaultOptions()
{
    auto options = RenderOptions {};
    options.sampleCount = 1;
    options.showSky = true;
    options.tonemapper = EACPModels::Render::Tonemapper::AcesHill;
    options.multiscatterSpecular = true;
    options.exposure = 1.5f;
    options.environmentIntensity = 1.8f;
    options.rtReflections = true;
    options.rtAo = true;
    options.rtGlobalIllumination = true;
    options.shadows.enabled = true;
    options.shadows.directionalMapSize = 4096;
    options.shadows.maxDistance = 80.f;
    options.temporalAntialiasing.enabled = true;
    options.temporalAntialiasing.sharpness = 0.4f;
    options.autoExposure.enabled = true;
    options.bloom.enabled = true;
    options.bloom.intensity = 0.2f;
    options.bloom.threshold = 3.f;
    return options;
}

int run(int argc, char** argv, Scene scene)
{
    auto line = CommandLine {};
    auto cli = eacp::Args::Parser {scene.title, "Renders a Lithophone model."};
    cli.option("--out", line.out, "write this PNG and exit without a window");
    cli.option("--size", line.size, "picture size as WxH");
    cli.option("--frames", line.frames, "frames drawn up to the one captured")
        .atLeast(1);
    cli.option("--time", line.time, "simulated seconds at the capture");
    cli.option("--cam", line.eye, "camera position as x,y,z");
    cli.option("--target", line.target, "camera target as x,y,z");
    cli.option("--fov", line.fov, "vertical field of view in degrees");
    cli.option("--sun", line.sun, "sun as elevation,azimuth in degrees");
    cli.flag("--no-rt", line.noRayTracing, "draw without any ray tracing");
    cli.flag("--dump-timing",
             line.dumpTiming,
             "with --out, print average CPU and GPU frame times");

    if (auto code = cli.exitCodeFor(cli.parse(argc, argv)))
        return *code;

    auto overrides =
        Overrides {.fovDegrees = line.fov, .noRayTracing = line.noRayTracing};

    if (!readPoint(line.eye, overrides.eye))
        return cli.fail("--cam wants x,y,z");

    if (!readPoint(line.target, overrides.target))
        return cli.fail("--target wants x,y,z");

    if (!readSun(line.sun, overrides))
        return cli.fail("--sun wants elevation,azimuth");

    auto size = parseNumbers(line.size, 'x', 2);

    if (!size || (*size)[0] < 1.f || (*size)[1] < 1.f)
        return cli.fail("--size wants WxH, as 1600x900");

    auto width = static_cast<int>((*size)[0]);
    auto height = static_cast<int>((*size)[1]);

    if (!line.out.empty())
    {
        settleExposureQuickly(scene.options);
        auto view = PreviewView {std::move(scene), overrides};
        return writeImage(view,
                          {.out = eacp::FilePath {line.out},
                           .width = width,
                           .height = height,
                           .frames = line.frames,
                           .time = std::max(line.time, 0.f),
                           .dumpTiming = line.dumpTiming});
    }

    auto window = eacp::Graphics::WindowOptions {
        .title = scene.title, .width = width, .height = height};

    return eacp::Graphics::runWindowedApp<PreviewView>(
        window, std::move(scene), overrides);
}
} // namespace Litho::Preview
