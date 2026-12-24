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
};

class EndCard
{
public:
    void update(const State& state, float dt);
    void draw(Canvas& canvas);

private:
    Presence presence;
    bool gamepad = false;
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
    Presence presence;
    bool gamepad = false;
    bool wanted = false;
    float shownFor = 0.f;
};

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
