#include "Elements.h"

namespace Litho::HUD
{
namespace
{
constexpr eacp::Maths::Vec3 stoneColours[] = {{1.00f, 0.55f, 0.12f},
                                              {1.00f, 0.30f, 0.22f},
                                              {0.95f, 0.25f, 0.60f},
                                              {0.50f, 0.40f, 1.00f},
                                              {0.20f, 0.85f, 0.90f}};

constexpr auto leaving = 1.1f;
} // namespace

LetterMotion driftingLetters(const Canvas& canvas,
                             const Presence& presence,
                             float delay,
                             float stagger,
                             float rise)
{
    return [&canvas, &presence, delay, stagger, rise](int index, float fromCentre)
    {
        auto wait = delay + stagger * (float) index;
        auto in = presence.entered(wait, 1.1f);
        auto out = presence.left(stagger * 0.5f * (float) index, leaving);
        auto lift = (1.f - easeOut(in)) * canvas.units(rise)
                    - out * out * canvas.units(rise * 1.6f);

        return LetterPose {.offset = {fromCentre * 0.10f * out * out, lift},
                           .alpha = easeInOut(in) * (1.f - easeInOut(out))};
    };
}

void drawStoneRule(Canvas& canvas,
                   Point centre,
                   float halfWidth,
                   const Presence& presence,
                   float delay,
                   float brightness)
{
    auto drawn = easeOut(presence.entered(delay, 1.6f));
    auto gone = easeInOut(presence.left(0.f, 0.8f));
    auto spacing = canvas.units(17.f);
    auto gap = spacing * 2.8f;
    auto wing = (canvas.units(halfWidth) - gap) * 0.5f * drawn;

    for (auto side: {-1.f, 1.f})
        canvas.shapes.rule({centre.x + side * (gap + wing), centre.y},
                           wing,
                           canvas.hairline(1.f),
                           withAlpha(ivory, 0.55f * drawn * (1.f - gone)));

    for (auto i = 0; i < 5; ++i)
    {
        auto in = presence.entered(delay + 0.25f + 0.11f * (float) i, 0.7f);
        auto alpha = easeInOut(in) * (1.f - gone);

        // A slow wave runs along the row, like a phrase being hummed.
        auto wave = breathe(canvas.time - 0.32f * (float) i, 3.6f);
        auto light = std::lerp(brightness, 1.f, wave * wave * wave);
        auto at = Point {centre.x + spacing * (float) (i - 2), centre.y};
        auto colour = displayed(stoneColours[i]);
        auto radius = canvas.units(2.9f) * (0.4f + 0.6f * easeOut(in));
        auto halo = canvas.units(15.f);

        canvas.shapes.glow(
            at, {halo, halo}, withAlpha(colour, 0.5f * light * alpha));
        canvas.shapes.disc(
            at, radius, withAlpha(blend(colour, ivory, 0.3f * light), alpha));
    }
}

void TitleCard::update(const State& state, float dt)
{
    presence.update(state.screen == Screen::Title, dt);
    gamepad = state.usingGamepad;
    touch = state.usingTouch;
}

void TitleCard::draw(Canvas& canvas)
{
    if (presence.isGone(2.5f))
        return;

    // In the sky: the title's camera keeps the Heart under it.
    auto name = fitted(canvas,
                       "LITHOPHONE",
                       {.size = 92.f, .weight = 300, .tracking = 38.f},
                       canvas.roomAcross());
    auto centre = Point {
        canvas.middle(),
        std::max(canvas.size.y * 0.2f, canvas.safe.top + canvas.units(name.size))};
    auto drift = -easeInOut(presence.left(0.f, 1.6f)) * canvas.units(26.f);
    auto there = easeInOut(presence.entered(0.f, 1.5f))
                 * (1.f - easeInOut(presence.left(0.f, 1.2f)));

    canvas.pool({centre.x, centre.y + canvas.units(20.f)},
                {canvas.size.x * 0.7f, canvas.size.y * 0.34f},
                0.5f * there);

    canvas.text("LITHOPHONE",
                {centre.x, centre.y},
                Align::Centre,
                name,
                ivory,
                driftingLetters(canvas, presence, 0.35f, 0.075f, 22.f));

    drawStoneRule(canvas,
                  {centre.x, centre.y + canvas.units(50.f) + drift * 0.6f},
                  std::min(330.f, canvas.roomAcross() * 0.5f / canvas.units(1.f)),
                  presence,
                  1.0f,
                  0.35f);

    auto calling = std::string_view {"make a sound, wake the sun"};
    auto callingStyle =
        legible(canvas, {.size = 22.f, .weight = 500, .tracking = 5.5f}, 14.f);
    auto callingDrop = 98.f + (callingStyle.size - 22.f) * 1.5f;

    canvas.text(calling,
                {centre.x, centre.y + canvas.units(callingDrop)},
                Align::Centre,
                fitted(canvas, calling, callingStyle, canvas.roomAcross()),
                withAlpha(ivory, 0.96f),
                driftingLetters(canvas, presence, 1.4f, 0.018f, 9.f));

    auto ready = easeInOut(presence.entered(2.6f, 1.f))
                 * (1.f - easeInOut(presence.left(0.f, 0.35f)));
    auto pulse = std::lerp(0.42f, 0.95f, breathe(presence.age() - 2.6f, 2.8f));
    auto baseline = canvas.bottom() - canvas.units(92.f);

    canvas.pool({canvas.size.x * 0.5f, canvas.size.y},
                {canvas.size.x * 0.6f, canvas.units(240.f)},
                0.4f * ready);

    auto style = Lettering {.size = 17.f, .weight = 500, .tracking = 4.5f};
    canvas.text(touch     ? "tap to begin"
                : gamepad ? "press start"
                          : "press any key",
                {canvas.middle(), baseline},
                Align::Centre,
                legible(canvas, style, 15.f),
                withAlpha(ivory, ready * pulse));
}

void EndCard::update(const State& state, float dt)
{
    presence.update(state.screen == Screen::End, dt);
    gamepad = state.usingGamepad;
    touch = state.usingTouch;
}

void EndCard::draw(Canvas& canvas)
{
    if (presence.isGone(2.5f))
        return;

    // In the sky over the finale's view, with the sun itself below the words.
    constexpr auto ruleHalfWidth = 250.f;
    auto news = std::string_view {"the sun is up"};
    auto newsStyle = fitted(canvas,
                            news,
                            {.size = 56.f, .weight = 500, .tracking = 9.f},
                            canvas.roomAcross());
    auto newsHeight = canvas.units(newsStyle.size);
    auto centre =
        Point {canvas.middle(),
               std::max(canvas.size.y * 0.1f, canvas.safe.top + newsHeight * 1.2f)};
    auto high = centre.y;
    centre.y = baselineUnder(canvas.controls.restart,
                             centre,
                             std::max(canvas.measure(news, newsStyle) * 0.5f,
                                      canvas.units(ruleHalfWidth)),
                             newsHeight * 0.75f);
    auto there = easeInOut(presence.entered(0.f, 1.5f))
                 * (1.f - easeInOut(presence.left(0.f, 1.2f)));

    // As wide as the sky, or it would be a dark cloud around the words.
    canvas.pool({centre.x, 0.f},
                {canvas.size.x, canvas.size.y * 0.24f + (centre.y - high) * 1.5f},
                0.42f * there);

    canvas.text(news,
                centre,
                Align::Centre,
                newsStyle,
                ivory,
                driftingLetters(canvas, presence, 0.3f, 0.06f, 18.f));

    drawStoneRule(canvas,
                  {centre.x, centre.y + canvas.units(36.f)},
                  ruleHalfWidth,
                  presence,
                  1.0f,
                  0.8f);

    auto ready = easeInOut(presence.entered(2.4f, 1.f))
                 * (1.f - easeInOut(presence.left(0.f, 0.35f)));
    auto pulse = std::lerp(0.75f, 1.f, breathe(presence.age() - 2.4f, 2.8f));

    auto words = touch     ? "tap replay to play again"
                 : gamepad ? "press back to play again"
                           : "press R to play again";
    auto style =
        fitted(canvas,
               words,
               legible(canvas, {.size = 14.f, .weight = 500, .tracking = 3.f}, 13.f),
               canvas.roomAcross());
    auto baseline = canvas.bottom() - canvas.units(40.f);
    auto lifted = canvas.safe.bottom;

    if (touch)
    {
        auto clear = baselineClearOf(canvas.controls,
                                     {canvas.middle(), baseline},
                                     canvas.measure(words, style) * 0.5f,
                                     canvas.units(style.size));
        lifted += baseline - clear;
        baseline = clear;
    }

    canvas.pool({canvas.size.x * 0.5f, canvas.size.y},
                {canvas.size.x * 0.28f, canvas.units(130.f) + lifted * 1.5f},
                0.45f * ready);
    canvas.text(words,
                {canvas.middle(), baseline},
                Align::Centre,
                style,
                withAlpha(ivory, ready * pulse));
}
} // namespace Litho::HUD
