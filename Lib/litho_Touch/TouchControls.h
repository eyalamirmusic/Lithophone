#pragma once

#include "TouchLayout.h"

#include <vector>

// Turns fingers into the game's controls: a floating stick on the left, looking
// on the right, and buttons.
namespace Litho::Touch
{
enum class Mode
{
    Title,
    Playing,

    // The end card is up; play goes on under it.
    Ended
};

struct Actions
{
    // At most 1 long; x is right, y is forward.
    Vec2 move;

    // Radians to turn by since the last take; x is right, y is up.
    Vec2 look;

    // Pressed since the last take.
    bool jump = false;
    bool strike = false;
    bool start = false;
    bool restart = false;
};

struct StickVisual
{
    bool visible = false;

    // Held by a finger; otherwise it rests at the lower left.
    bool active = false;

    Vec2 base;
    Vec2 knob;
    float radius = 0.f;
};

struct ButtonVisual
{
    Vec2 center;
    float radius = 0.f;
    bool held = false;
    bool visible = false;
};

struct Visuals
{
    StickVisual stick;
    ButtonVisual jump;
    ButtonVisual strike;
    ButtonVisual restart;
};

class TouchControls
{
public:
    // Both do nothing when nothing changed, so they may be called every frame.
    // Turning the device lets go of every finger.
    void setLayout(const Vec2& size, const Insets& safeInsets = {});
    void setMode(Mode newMode);

    void began(int id, const Vec2& position);
    void moved(int id, const Vec2& position);
    void ended(int id);

    // Forgets every finger, and whatever has not been taken.
    void cancelAll();

    // Call once per frame: clears the look and the presses.
    Actions take();

    Visuals visuals() const;

private:
    enum class Role
    {
        // Ignored until lifted.
        None,
        Tap,
        Stick,
        Look,
        Jump,
        Strike,
        Restart
    };

    struct Finger
    {
        int id = 0;
        Role role = Role::None;
        Vec2 position;
    };

    static bool isButton(Role role);

    Finger* find(int id);
    void forget(int id);
    const Finger* holderOf(Role role) const;
    Role roleAt(const Vec2& position) const;
    bool isLooking(const Finger& finger) const;
    void press(Role role);
    void letGoOfAll();
    void trailStick(const Vec2& finger);
    Vec2 stickOffset() const;
    Vec2 move() const;

    Vec2 size;
    Insets insets;
    Layout layout;
    Mode mode = Mode::Title;
    std::vector<Finger> fingers;
    Vec2 stickBase;

    // The look and the presses, until they are taken.
    Actions pending;
};
} // namespace Litho::Touch
