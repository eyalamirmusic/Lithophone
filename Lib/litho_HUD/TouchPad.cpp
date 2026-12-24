#include "Elements.h"

namespace Litho::HUD
{
namespace
{
constexpr auto arriving = 0.6f;
constexpr auto leaving = 0.35f;

float approach(float from, float to, float rate, float dt)
{
    return std::lerp(to, from, std::exp(-rate * dt));
}

// A thin ring on a faint pane of shade, which carries it over a bright sky.
void drawPane(Canvas& canvas, Point centre, float radius, float light, float alpha)
{
    auto shade = std::lerp(0.16f, 0.26f, canvas.daylight);
    auto rim = std::lerp(std::lerp(0.38f, 0.62f, canvas.daylight), 0.95f, light);
    auto stroke = std::lerp(1.25f, 2.f, light);

    canvas.shapes.glow(centre,
                       {radius * 1.45f, radius * 1.45f},
                       withAlpha(canvas.shadeColour(), shade * alpha));
    canvas.shapes.disc(
        centre, radius, withAlpha(canvas.shadeColour(), shade * alpha));
    canvas.shapes.disc(centre, radius, withAlpha(ivory, 0.2f * light * alpha));
    canvas.shapes.ring(centre, radius, stroke, withAlpha(ivory, rim * alpha));
}
} // namespace

void drawTouchGlyph(Canvas& canvas,
                    TouchGlyph glyph,
                    Point centre,
                    float radius,
                    const Color& colour)
{
    if (glyph == TouchGlyph::Jump)
    {
        // A chevron of beads, brightest at its tip.
        for (auto i = -2; i <= 2; ++i)
        {
            auto away = (float) std::abs(i);
            auto at = Point {centre.x + 0.17f * radius * (float) i,
                             centre.y + (0.17f * away - 0.19f) * radius};
            canvas.shapes.disc(
                at, 0.075f * radius, withAlpha(colour, 1.f - 0.2f * away));
        }
    }
    else if (glyph == TouchGlyph::Strike)
    {
        // A struck note, rippling like the phrase's own.
        canvas.shapes.disc(centre, 0.13f * radius, colour);
        canvas.shapes.ring(centre,
                           0.36f * radius,
                           std::max(0.05f * radius, canvas.pixel()),
                           withAlpha(colour, 0.7f));
    }
}

Lettering legible(const Canvas& canvas, Lettering style, float points)
{
    if (!canvas.touch)
        return style;

    auto growth = std::max(points / canvas.units(style.size), 1.f);
    style.size *= growth;
    style.tracking *= growth;
    return style;
}

Lettering fitted(Canvas& canvas, std::string_view text, Lettering style, float width)
{
    auto natural = canvas.measure(text, style);

    if (natural > width)
    {
        style.size *= width / natural;
        style.tracking *= width / natural;
    }

    return style;
}

float baselineUnder(const TouchButton& button,
                    Point baseline,
                    float halfWidth,
                    float height)
{
    constexpr auto gap = 14.f;
    auto beside =
        std::abs(button.centre.x - baseline.x) >= button.radius + halfWidth + gap;

    if (!button.visible || beside)
        return baseline.y;

    return std::max(baseline.y, button.centre.y + button.radius + gap + height);
}

float baselineClearOf(const TouchControls& controls,
                      Point baseline,
                      float halfWidth,
                      float height)
{
    constexpr auto gap = 14.f;
    auto y = baseline.y;

    auto avoid = [&](Point centre, float radius)
    {
        auto beside =
            std::abs(centre.x - baseline.x) >= radius + halfWidth + gap;
        auto above = y <= centre.y - radius - gap;
        auto below = y - height >= centre.y + radius + gap;

        if (!beside && !above && !below)
            y = centre.y - radius - gap;
    };

    // Rising clear of one can meet another, so once for each.
    for (auto pass = 0; pass < 4; ++pass)
    {
        if (controls.stick.radius > 0.f)
            avoid(controls.stick.centre, controls.stick.radius);

        for (const auto* button:
             {&controls.jump, &controls.strike, &controls.restart})
            if (button->visible)
                avoid(button->centre, button->radius);
    }

    return y;
}

void TouchPad::Control::update(bool shouldShow, bool pressed, float dt)
{
    presence.update(shouldShow, dt);
    light = approach(light, shouldShow && pressed ? 1.f : 0.f, 18.f, dt);
}

float TouchPad::Control::alpha() const
{
    return easeInOut(presence.entered(0.f, arriving))
           * (1.f - easeInOut(presence.left(0.f, leaving)));
}

void TouchPad::follow(Control& control,
                      const TouchButton& button,
                      bool allowed,
                      float dt)
{
    auto shows = allowed && button.visible && button.radius > 0.f;

    // One that leaves fades where it was.
    if (shows)
    {
        control.centre = button.centre;
        control.radius = button.radius;
    }

    control.update(shows, button.held, dt);
}

void TouchPad::followStick(const TouchStick& given, bool allowed, float dt)
{
    auto shows = allowed && given.radius > 0.f;

    if (shows)
    {
        stick.radius = given.radius;

        if (given.active || stick.presence.isGone(leaving))
            stick.centre = given.centre;
        else
        {
            // A stick that came to the thumb glides back to its place.
            stick.centre.x = approach(stick.centre.x, given.centre.x, 14.f, dt);
            stick.centre.y = approach(stick.centre.y, given.centre.y, 14.f, dt);
        }
    }

    if (shows && given.active)
        knobOffset = {given.knob.x - given.centre.x, given.knob.y - given.centre.y};
    else
        knobOffset = {approach(knobOffset.x, 0.f, 18.f, dt),
                      approach(knobOffset.y, 0.f, 18.f, dt)};

    stick.update(shows, given.active, dt);
}

void TouchPad::update(const State& state, float dt)
{
    auto allowed = state.usingTouch && state.letterbox < 0.5f;
    auto playing = allowed && state.screen != Screen::Title;

    followStick(state.touch.stick, playing, dt);
    follow(jump, state.touch.jump, playing, dt);
    follow(strike, state.touch.strike, playing, dt);
    follow(restart, state.touch.restart, allowed, dt);
}

void TouchPad::drawStick(Canvas& canvas) const
{
    if (stick.presence.isGone(leaving))
        return;

    auto alpha = stick.alpha();
    auto light = stick.light;
    auto knob = Point {stick.centre.x + knobOffset.x, stick.centre.y + knobOffset.y};
    auto knobRadius = stick.radius * 0.4f;
    auto rest = std::lerp(0.12f, 0.24f, canvas.daylight);

    drawPane(canvas, stick.centre, stick.radius, 0.45f * light, 0.8f * alpha);
    canvas.shapes.glow(knob,
                       {knobRadius * 2.2f, knobRadius * 2.2f},
                       withAlpha(ivory, 0.22f * light * alpha));
    canvas.shapes.disc(
        knob, knobRadius, withAlpha(ivory, std::lerp(rest, 0.5f, light) * alpha));
    canvas.shapes.ring(knob,
                       knobRadius,
                       1.25f,
                       withAlpha(ivory, std::lerp(0.45f, 0.95f, light) * alpha));
}

void TouchPad::drawButton(Canvas& canvas, const Control& control, TouchGlyph glyph)
{
    if (control.presence.isGone(leaving))
        return;

    auto alpha = control.alpha();
    auto light = control.light;
    auto radius = control.radius * (1.f + 0.06f * light);
    auto ink = withAlpha(ivory, std::lerp(0.78f, 1.f, light) * alpha);

    canvas.shapes.glow(control.centre,
                       {radius * 1.7f, radius * 1.7f},
                       withAlpha(ivory, 0.2f * light * alpha));
    drawPane(canvas, control.centre, radius, light, alpha);

    if (glyph != TouchGlyph::None)
    {
        drawTouchGlyph(canvas, glyph, control.centre, radius, ink);
        return;
    }

    // Points into design units, which lettering is given in.
    auto size = 0.42f * radius / canvas.units(1.f);
    canvas.text("replay",
                {control.centre.x, control.centre.y + 0.13f * radius},
                Align::Centre,
                {.size = size, .weight = 600, .tracking = 0.03f * size},
                ink);
}

void TouchPad::draw(Canvas& canvas)
{
    drawStick(canvas);
    drawButton(canvas, jump, TouchGlyph::Jump);
    drawButton(canvas, strike, TouchGlyph::Strike);
    drawButton(canvas, restart, TouchGlyph::None);
}
} // namespace Litho::HUD
