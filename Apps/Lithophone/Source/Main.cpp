#include "GameWindow.h"
#include "Platform.h"

#include <EACPModelsRender/Capture/Still.h>

#include <eacp/Core/App/Args.h>

#include <algorithm>
#include <cmath>

namespace
{
using Litho::Options;

int capture(const Options& options, EACPModels::Render::StillSettings still)
{
    auto frames = (int) std::lround(options.at * 60.0);
    auto wanted = (int) std::lround(options.drawSeconds * 60.0);
    still.output = eacp::FilePath {options.out};
    still.frames = std::clamp(frames, 1, std::max(wanted, 1));

    auto app = Litho::App {options};
    auto view = Litho::GameView {app};
    view.keepsTiming = options.timing;
    view.skipAhead(options.at - (double) still.seconds());
    auto code = EACPModels::Render::renderStill(view, still, "Lithophone");

    if (options.timing)
        view.frameTiming().print();

    return code;
}
} // namespace

int main(int argc, char** argv)
{
    auto options = Litho::Platform::defaultOptions();
    auto cli = eacp::Args::Parser {"Lithophone", "Make a sound, wake the sun."};
    cli.option("--out", options.out, "write one frame to this PNG and exit");
    cli.option("--at", options.at, "simulated seconds at which --out captures");
    cli.option("--size", options.size, "with --out: the picture's size as WxH");
    cli.flag("--autoplay", options.autoplay, "let the bot play");
    cli.option("--seed", options.seed, "picks the melody");
    auto quality = std::optional<Litho::Render::Quality> {};
    cli.option("--quality", quality, "web, low, medium or high; the device's by default");
    cli.option("--render-height",
               options.renderHeight,
               "the window's tallest drawable in pixels, 0 for no limit");
    cli.option("--render-scale",
               options.renderScale,
               "hold the scene at this share of the drawable's sides, 0.25 to 1");
    cli.flag("--no-dynamic-resolution",
             options.noDynamicResolution,
             "do not adapt the scene's resolution to the frame rate");
    cli.option("--dawn", options.dawn, "debug: hold the dawn here, 0 to 1");
    cli.option("--phase", options.phase, "debug: start in this phase");
    cli.flag("--mute", options.mute, "no sound");
    cli.option("--wav", options.wav, "with --out: write the sound to this WAV");
    cli.flag("--windowed",
             options.windowed,
             "do not start in full screen; a size may follow, as 1280x720");
    cli.positional(options.windowSize, "WxH", "the window's size, in points");
    cli.option("--quit-after",
               options.quitAfter,
               "close the window after this many real seconds");
    cli.flag("--no-hud", options.noHud, "leave out the text and the interface");
    cli.flag("--log", options.log, "print the phase changes");

    cli.option("--visit", options.visit, "debug: send the bot to pool or chimes");
    cli.flag("--detours",
             options.detours,
             "debug: with --autoplay: play so that every sound is heard");
    cli.flag("--physics-report",
             options.physicsReport,
             "debug: print the physics' cost and contacts at the end");
    cli.option("--draw-seconds",
               options.drawSeconds,
               "with --out: draw this long before the picture, for particles");
    cli.flag("--timing", options.timing, "print average frame times at the end");
    cli.flag("--no-effects", options.noEffects, "debug: no lights or particles");
    cli.option("--plants", options.plants, "debug: plant this densely, 0 to 1");
    cli.option("--portrait",
               options.portrait,
               "debug: stay close on Pip, this many degrees from his front");
    cli.option("--dawn-sweep",
               options.dawnSweep,
               "debug: take dawn from 0 to 1 in this many seconds, logging it");

    if (auto code = cli.exitCodeFor(cli.parse(argc, argv)))
        return *code;

    options.quality = quality ? *quality : Litho::Platform::deviceQuality();

    auto still = EACPModels::Render::withSize({}, options.size);

    if (!still)
        return cli.fail("--size wants WxH, as 1600x900");

    if (!EACPModels::Render::withSize({}, options.windowSize))
        return cli.fail("--windowed wants WxH, as 1280x720");

    if (!options.wav.empty() && options.out.empty())
        return cli.fail("--wav needs --out");

    if (!options.out.empty())
        return capture(options, *still);

    return eacp::Apps::run<Litho::GameWindow>(options);
}
