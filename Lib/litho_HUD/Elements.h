#pragma once

#include "Canvas.h"
#include "Motion.h"
#include "State.h"

#include <array>
#include <string>
#include <vector>

namespace Litho::HUD
{
class TitleCard
{
public:
    void update(const State& state, float dt);
    void draw(Canvas& canvas);

private:
    Presence presence;
    bool gamepad = false;
    bool touch = false;
};

class EndCard
{
public:
    void update(const State& state, float dt);
    void draw(Canvas& canvas);

private:
    Presence presence;
    bool gamepad = false;
    bool touch = false;
};

class PhraseTracker
{
public:
    void update(const State& state, float dt);
    void draw(Canvas& canvas);

private:
    struct Pip
    {
        Spring fill;
        Spring swell;
        Color colour;
        float sinceRipple = 100.f;

        // Counts down to a ripple when positive.
        float rippleIn = 0.f;
        bool lit = false;
    };

    void ripple(Pip& pip, float kick);

    std::vector<Pip> pips;
    Presence presence;
    Spring shake;
    Prompt lastPrompt = Prompt::None;
    int heard = 0;
    int lastSinging = -1;
    int lastProgress = 0;
    int awaited = -1;
    float draining = 0.f;
    float error = 0.f;
};

class PromptLine
{
public:
    void update(const State& state, float dt);
    void drawShade(Canvas& canvas);

    // In the lower bar, like a subtitle, while the letterbox is closed.
    void drawWords(Canvas& canvas, float letterbox);

private:
    struct Line
    {
        std::string words;
        Presence presence;
        bool pulses = false;
        float lifetime = 0.f;
    };

    std::vector<Line> lines;
    Presence shading;
};

class RoundMarks
{
public:
    void update(const State& state, float dt);
    void draw(Canvas& canvas);

private:
    struct Mark
    {
        Spring fill;
        float flash = 0.f;
        bool done = false;
    };

    std::array<Mark, 3> marks;
    Presence presence;
    int current = -1;
};

class ControlHints
{
public:
    void update(const State& state, float dt);
    void draw(Canvas& canvas);

private:
    void drawTouch(Canvas& canvas);

    Presence presence;
    bool gamepad = false;
    bool touch = false;
    bool wanted = false;
    float shownFor = 0.f;
};

enum class TouchGlyph
{
    None,
    Jump,
    Strike
};

// Centred, for a button of the given radius in points.
void drawTouchGlyph(Canvas& canvas,
                    TouchGlyph glyph,
                    Point centre,
                    float radius,
                    const Color& colour);

// The stick and the buttons. Works in points, never in design units.
class TouchPad
{
public:
    void update(const State& state, float dt);
    void draw(Canvas& canvas);

private:
    struct Control
    {
        void update(bool shouldShow, bool pressed, float dt);
        float alpha() const;

        Presence presence;
        Point centre;
        float radius = 0.f;

        // 0 at rest, 1 under a finger.
        float light = 0.f;
    };

    static void follow(Control& control,
                       const TouchButton& button,
                       bool allowed,
                       float dt);
    void followStick(const TouchStick& given, bool allowed, float dt);
    static void drawButton(Canvas& canvas, const Control& control, TouchGlyph glyph);
    void drawStick(Canvas& canvas) const;

    Control stick;
    Point knobOffset;
    Control jump;
    Control strike;
    Control restart;
};

// The style, enlarged on a touch screen to be at least so many points tall.
Lettering legible(const Canvas& canvas, Lettering style, float points);

// The style, reduced until the line is no wider than that many points.
Lettering
    fitted(Canvas& canvas, std::string_view text, Lettering style, float width);

// Where the prompt and the phrase's notes under it go: at the foot of the
// screen, or over the touch controls when there is no room between them.
struct PhrasePlace
{
    // Of the prompt and the notes, for a touch screen.
    float growth = 1.f;

    // How far the controls pushed them up.
    float lift = 0.f;

    // From the bottom of the screen, with no letterbox.
    float wordsHeight = 0.f;

    // The box around both.
    float top = 0.f;
    float halfWidth = 0.f;
};

PhrasePlace placePhrase(Canvas& canvas);

// Where a centred line can have its baseline, at or above the given one,
// without running under a control.
float baselineClearOf(const TouchControls& controls,
                      Point baseline,
                      float halfWidth,
                      float height);

// The same for a line near the top, which goes under the button instead.
float baselineUnder(const TouchButton& button,
                    Point baseline,
                    float halfWidth,
                    float height);

class Letterbox
{
public:
    void update(const State& state, float dt);
    float heightFor(const Canvas& canvas) const;
    float amount() const { return std::clamp(closed.value, 0.f, 1.f); }
    void draw(Canvas& canvas);

private:
    Spring closed;
};

// Five small lights, one per singing stone, sitting on a fading hairline.
void drawStoneRule(Canvas& canvas,
                   Point centre,
                   float halfWidth,
                   const Presence& presence,
                   float delay,
                   float brightness);

// A line of text whose letters arrive one after another and drift off.
LetterMotion driftingLetters(const Canvas& canvas,
                             const Presence& presence,
                             float delay,
                             float stagger,
                             float rise);
} // namespace Litho::HUD
