#pragma once

#include <eacp/Core/Maths/Maths.h>

#include <vector>

namespace Litho::HUD
{
enum class Screen
{
    Title,
    Playing,
    End
};

enum class Prompt
{
    None,
    PressToStart,
    Listen,
    YourTurn,
    TryAgain,
    RoundComplete,
    Finale,
    FreePlay
};

// Everything the overlay shows, filled by the app every frame.
struct State
{
    Screen screen = Screen::Title;
    Prompt prompt = Prompt::None;

    int phraseLength = 0;

    // Notes answered correctly so far.
    int progress = 0;

    // The note being sung now, or -1 between notes.
    int singingIndex = -1;

    // Linear RGB, one per phrase note.
    std::vector<eacp::Maths::Vec3> noteColours;

    // The round being played, 0 to 2. Move it on when the next phrase starts:
    // Prompt::RoundComplete already counts the round as done.
    int round = 0;

    // Set for one frame when the player errs.
    bool wrongPulse = false;

    // 0 open, 1 cinematic.
    float letterbox = 0.f;

    // 0 night, 1 sunrise: how much shade the text needs behind it.
    float daylight = 0.f;

    bool usingGamepad = false;
    bool showControls = false;

    // Seconds; drives the idle pulses only.
    float time = 0.f;
};
} // namespace Litho::HUD
