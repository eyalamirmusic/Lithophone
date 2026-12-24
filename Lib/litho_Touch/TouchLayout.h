#pragma once

#include <litho_Core/Maths.h>

// Where the on-screen controls sit. All in view points, y down.
namespace Litho::Touch
{
struct Insets
{
    float left = 0.f;
    float top = 0.f;
    float right = 0.f;
    float bottom = 0.f;
};

struct Circle
{
    Vec2 center;
    float radius = 0.f;
};

struct Layout
{
    // The part of the view clear of notches and system bars.
    Vec2 safeMin;
    Vec2 safeMax;

    // Fingers landing left of this steer; the others look.
    float stickZoneEnd = 0.f;

    Circle restingStick;
    Circle jump;
    Circle strike;
    Circle restart;

    // Radians to turn by for each point dragged.
    float lookPerPoint = 0.f;
};

Layout makeLayout(const Vec2& size, const Insets& safeInsets);

// The nearest center that keeps the whole circle in the safe area.
Vec2 keptInside(const Layout& layout, const Circle& circle);

// Fingers are blunt: a button takes touches a little outside its drawn edge.
bool isHit(const Circle& button, const Vec2& position);
} // namespace Litho::Touch
