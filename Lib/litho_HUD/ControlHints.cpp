#include "Elements.h"

namespace Litho::HUD
{
namespace
{
constexpr auto stayFor = 9.f;
constexpr auto labelStyle =
    Lettering {.size = 15.f, .weight = 500, .tracking = 1.2f};
constexpr auto capStyle =
    Lettering {.size = 12.f, .weight = 600, .tracking = 0.6f, .shadow = 0.5f};

struct Hint
{
    std::string_view cap;
    std::string_view label;
};

constexpr Hint keyboardHints[] = {
    {"WASD", "move"}, {"mouse", "look"}, {"space", "jump"}, {"click", "strike"}};
constexpr Hint gamepadHints[] = {
    {"L", "move"}, {"R", "look"}, {"A", "jump"}, {"X", "strike"}};

struct TouchHint
{
    std::string_view cap;
    TouchGlyph glyph;
    std::string_view label;
    bool left;

    // Counted up from the controls.
    int row;
};

constexpr TouchHint touchHints[] = {
    {"left thumb", TouchGlyph::None, "move", true, 0},
    {"drag", TouchGlyph::None, "look", false, 2},
    {{}, TouchGlyph::Jump, "jump", false, 1},
    {{}, TouchGlyph::Strike, "strike", false, 0}};

// The column of hints over the controls on one side: its outer edge and the
// middle of its lowest row.
struct Column
{
    float edge;
    float y;
};

Column leftColumn(const TouchControls& controls, Column fallback)
{
    const auto& stick = controls.stick;

    if (stick.radius <= 0.f)
        return fallback;

    // The knob reaches past the ring when it is pushed all the way.
    return {stick.centre.x - stick.radius,
            stick.centre.y - stick.radius * 1.4f - 18.f};
}

Column rightColumn(const TouchControls& controls, Column fallback)
{
    auto column = Column {0.f, fallback.y};
    auto found = false;

    for (const auto* button: {&controls.jump, &controls.strike})
    {
        if (!button->visible)
            continue;

        column.edge = std::max(column.edge, button->centre.x + button->radius);
        column.y = std::min(column.y, button->centre.y - button->radius - 26.f);
        found = true;
    }

    return found ? column : fallback;
}
} // namespace

void ControlHints::update(const State& state, float dt)
{
    auto wants = state.showControls && state.screen == Screen::Playing;

    if ((wants && !wanted) || state.usingGamepad != gamepad
        || state.usingTouch != touch)
        shownFor = 0.f;

    wanted = wants;
    gamepad = state.usingGamepad;
    touch = state.usingTouch;

    shownFor += dt;
    presence.update(wants && shownFor < stayFor, dt);
}

void ControlHints::draw(Canvas& canvas)
{
    if (presence.isGone(2.f))
        return;

    if (touch)
    {
        drawTouch(canvas);
        return;
    }

    const auto& hints = gamepad ? gamepadHints : keyboardHints;
    auto margin = canvas.units(48.f);
    auto rowHeight = canvas.units(36.f);
    auto capHalfHeight = canvas.units(12.f);
    auto gap = canvas.units(13.f);
    auto bottom = canvas.bottom() - canvas.units(58.f);
    auto there = easeInOut(presence.entered(0.3f, 0.9f))
                 * (1.f - easeInOut(presence.left(0.f, 1.4f)));

    for (auto side: {0.f, 1.f})
        canvas.pool({canvas.size.x * side, canvas.size.y},
                    {canvas.units(520.f), canvas.units(300.f)},
                    0.5f * there);

    for (auto i = 0; i < 4; ++i)
    {
        const auto& hint = hints[i];
        auto left = i < 2;
        auto delay = 0.3f + 0.1f * (float) i;
        auto in = presence.entered(delay, 0.8f);
        auto alpha = easeInOut(in) * (1.f - easeInOut(presence.left(0.f, 1.4f)));
        auto side = left ? 1.f : -1.f;

        auto y = bottom - rowHeight * (float) (1 - i % 2);
        auto capHalfWidth =
            std::max(canvas.measure(hint.cap, capStyle) * 0.5f + canvas.units(9.f),
                     capHalfHeight);
        auto edge = left ? canvas.left() + margin : canvas.right() - margin;
        edge -= side * canvas.units(12.f) * (1.f - easeOut(in));
        auto capCentre = edge + side * capHalfWidth;

        canvas.shapes.outline({capCentre, y},
                              {capHalfWidth, capHalfHeight},
                              gamepad ? capHalfHeight : canvas.units(5.f),
                              canvas.hairline(1.f),
                              withAlpha(ivory, 0.55f * alpha));
        canvas.text(hint.cap,
                    {capCentre, y + canvas.units(4.3f)},
                    Align::Centre,
                    capStyle,
                    withAlpha(ivory, 0.8f * alpha));
        canvas.text(hint.label,
                    {capCentre + side * (capHalfWidth + gap), y + canvas.units(5.f)},
                    left ? Align::Left : Align::Right,
                    labelStyle,
                    withAlpha(ivory, 0.72f * alpha));
    }
}

// Rows over the controls themselves, each button's hint wearing its glyph.
void ControlHints::drawTouch(Canvas& canvas)
{
    auto labels = legible(canvas, labelStyle, 12.f);
    auto caps = legible(canvas, capStyle, 11.f);
    auto em = canvas.units(labels.size);
    auto capHalfHeight = em * 0.8f;
    auto rowHeight = em * 2.f;
    auto margin = canvas.units(48.f);
    auto bottom = canvas.bottom() - canvas.units(58.f);

    auto capHalfWidthOf = [&](const TouchHint& hint)
    {
        return hint.cap.empty()
                   ? capHalfHeight
                   : canvas.measure(hint.cap, caps) * 0.5f + capHalfHeight * 0.8f;
    };

    auto left = leftColumn(canvas.controls, {canvas.left() + margin, bottom});
    auto right = rightColumn(canvas.controls, {canvas.right() - margin, bottom});

    // On a narrow screen the prompt is between the columns: they go over it.
    auto phrase = placePhrase(canvas);

    for (const auto& hint: touchHints)
    {
        auto& column = hint.left ? left : right;
        auto width = capHalfWidthOf(hint) * 2.f + em * 0.8f
                     + canvas.measure(hint.label, labels);
        auto room = std::abs(canvas.middle() - column.edge) - phrase.halfWidth;

        if (width + em > room)
            column.y = std::min(column.y, phrase.top - rowHeight);
    }

    auto gone = 1.f - easeInOut(presence.left(0.f, 1.4f));
    auto there = easeInOut(presence.entered(0.3f, 0.9f)) * gone;

    canvas.pool({0.f, left.y}, {em * 18.f, em * 9.f}, 0.5f * there);
    canvas.pool(
        {canvas.size.x, right.y - rowHeight}, {em * 18.f, em * 11.f}, 0.5f * there);

    for (auto i = 0; i < (int) std::size(touchHints); ++i)
    {
        const auto& hint = touchHints[i];
        const auto& column = hint.left ? left : right;
        auto in = presence.entered(0.3f + 0.1f * (float) i, 0.8f);
        auto alpha = easeInOut(in) * gone;
        auto side = hint.left ? 1.f : -1.f;
        auto y = column.y - rowHeight * (float) hint.row;
        auto capHalfWidth = capHalfWidthOf(hint);
        auto edge = column.edge - side * em * 0.8f * (1.f - easeOut(in));
        auto capCentre = edge + side * capHalfWidth;

        canvas.shapes.outline({capCentre, y},
                              {capHalfWidth, capHalfHeight},
                              capHalfHeight,
                              canvas.hairline(1.f),
                              withAlpha(ivory, 0.55f * alpha));

        if (hint.glyph != TouchGlyph::None)
            drawTouchGlyph(canvas,
                           hint.glyph,
                           {capCentre, y},
                           capHalfHeight * 1.65f,
                           withAlpha(ivory, alpha));
        else
            canvas.text(hint.cap,
                        {capCentre, y + canvas.units(caps.size) * 0.34f},
                        Align::Centre,
                        caps,
                        withAlpha(ivory, 0.8f * alpha));

        canvas.text(hint.label,
                    {capCentre + side * (capHalfWidth + em * 0.8f), y + em * 0.33f},
                    hint.left ? Align::Left : Align::Right,
                    labels,
                    withAlpha(ivory, 0.92f * alpha));
    }
}
} // namespace Litho::HUD
