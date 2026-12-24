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
} // namespace

void ControlHints::update(const State& state, float dt)
{
    auto wants = state.showControls && state.screen == Screen::Playing;

    if ((wants && !wanted) || state.usingGamepad != gamepad)
        shownFor = 0.f;

    wanted = wants;
    gamepad = state.usingGamepad;
    shownFor += dt;
    presence.update(wants && shownFor < stayFor, dt);
}

void ControlHints::draw(Canvas& canvas)
{
    if (presence.isGone(2.f))
        return;

    const auto& hints = gamepad ? gamepadHints : keyboardHints;
    auto margin = canvas.units(48.f);
    auto rowHeight = canvas.units(36.f);
    auto capHalfHeight = canvas.units(12.f);
    auto gap = canvas.units(13.f);
    auto bottom = canvas.size.y - canvas.barHeight - canvas.units(58.f);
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
        auto edge = left ? margin : canvas.size.x - margin;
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
} // namespace Litho::HUD
