#pragma once

#include <litho_Game/Session.h>
#include <litho_Render/GameRenderer.h>

#include <cstdint>
#include <optional>
#include <string>

namespace Litho
{
// What the command line asks for.
struct Options
{
    // A picture to write instead of opening a window.
    std::string out;
    double at = 2.0;
    std::string size {"1600x900"};

    bool autoplay = false;
    std::uint64_t seed = 1;
    Render::Quality quality = Render::Quality::High;

    // The tallest drawable of a window, in pixels, in place of the quality's own;
    // 0 is no limit.
    std::optional<int> renderHeight;

    // The share of the drawable's sides the scene is drawn at, held there.
    std::optional<float> renderScale;
    bool noDynamicResolution = false;
    std::optional<float> dawn;
    std::optional<Game::Phase> phase;
    bool mute = false;

    // Where --out also writes what the game sounded like up to the picture.
    std::string wav;

    // The window's size counts once it is out of full screen, too.
    bool windowed = false;
    std::string windowSize {"1280x720"};

    // Real seconds after which the window closes; 0 is never.
    double quitAfter = 0.0;
    bool noHud = false;

    // Prints the phase changes with their simulated times.
    bool log = false;

    // Debug: where the bot goes instead of playing, pool or chimes.
    std::string visit;

    // Debug: the bot also errs, jumps, wades, kicks a rock and rings the chimes.
    bool detours = false;

    // Debug: prints what the physics cost and did, at the end.
    bool physicsReport = false;

    // How long before the picture --out begins to draw rather than simulate alone.
    double drawSeconds = 1.0;

    // Prints the average frame times at the end.
    bool timing = false;

    // Debug: seconds in which dawn goes from 0 to 1, printing the look; 0 is off.
    float dawnSweep = 0.f;

    // Debug: leaves out the light effects and the particles.
    bool noEffects = false;

    // Debug: how densely it is planted, in place of the quality's own: 0 to 1.
    std::optional<float> plants;

    // Debug: keeps the camera close on Pip, this many degrees round from his front
    // toward his right.
    std::optional<float> portrait;
};
} // namespace Litho
