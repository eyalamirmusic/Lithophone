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
}

void TitleCard::draw(Canvas& canvas)
{
    if (presence.isGone(2.5f))
        return;

    // In the sky: the title's camera keeps the Heart under it.
    auto centre = Point {canvas.size.x * 0.5f, canvas.size.y * 0.2f};
    auto drift = -easeInOut(presence.left(0.f, 1.6f)) * canvas.units(26.f);
    auto there = easeInOut(presence.entered(0.f, 1.5f))
                 * (1.f - easeInOut(presence.left(0.f, 1.2f)));

    canvas.pool({centre.x, centre.y + canvas.units(20.f)},
                {canvas.size.x * 0.7f, canvas.size.y * 0.34f},
                0.5f * there);

    canvas.text("LITHOPHONE",
                {centre.x, centre.y},
                Align::Centre,
                {.size = 92.f, .weight = 300, .tracking = 38.f},
                ivory,
                driftingLetters(canvas, presence, 0.35f, 0.075f, 22.f));

    drawStoneRule(canvas,
                  {centre.x, centre.y + canvas.units(50.f) + drift * 0.6f},
                  330.f,
                  presence,
                  1.0f,
                  0.35f);

    canvas.text("make a sound, wake the sun",
                {centre.x, centre.y + canvas.units(98.f)},
                Align::Centre,
                {.size = 22.f, .weight = 500, .tracking = 5.5f},
                withAlpha(ivory, 0.96f),
                driftingLetters(canvas, presence, 1.4f, 0.018f, 9.f));

    auto ready = easeInOut(presence.entered(2.6f, 1.f))
                 * (1.f - easeInOut(presence.left(0.f, 0.35f)));
    auto pulse = std::lerp(0.42f, 0.95f, breathe(presence.age() - 2.6f, 2.8f));
    auto baseline = canvas.size.y - canvas.barHeight - canvas.units(92.f);

    canvas.pool({canvas.size.x * 0.5f, canvas.size.y},
                {canvas.size.x * 0.6f, canvas.units(240.f)},
                0.4f * ready);
    canvas.text(gamepad ? "press start" : "press any key",
                {canvas.size.x * 0.5f, baseline},
                Align::Centre,
                {.size = 17.f, .weight = 500, .tracking = 4.5f},
                withAlpha(ivory, ready * pulse));
}

void EndCard::update(const State& state, float dt)
{
    presence.update(state.screen == Screen::End, dt);
    gamepad = state.usingGamepad;
}

void EndCard::draw(Canvas& canvas)
{
    if (presence.isGone(2.5f))
        return;

    // In the sky over the finale's view, with the sun itself below the words.
    auto centre = Point {canvas.size.x * 0.5f, canvas.size.y * 0.1f};
    auto there = easeInOut(presence.entered(0.f, 1.5f))
                 * (1.f - easeInOut(presence.left(0.f, 1.2f)));

    // As wide as the sky, or it would be a dark cloud around the words.
    canvas.pool({centre.x, 0.f},
                {canvas.size.x, canvas.size.y * 0.24f},
                0.42f * there);

    canvas.text("the sun is up",
                centre,
                Align::Centre,
                {.size = 56.f, .weight = 500, .tracking = 9.f},
                ivory,
                driftingLetters(canvas, presence, 0.3f, 0.06f, 18.f));

    drawStoneRule(canvas,
                  {centre.x, centre.y + canvas.units(36.f)},
                  250.f,
                  presence,
                  1.0f,
                  0.8f);

    auto ready = easeInOut(presence.entered(2.4f, 1.f))
                 * (1.f - easeInOut(presence.left(0.f, 0.35f)));
    auto pulse = std::lerp(0.75f, 1.f, breathe(presence.age() - 2.4f, 2.8f));

    auto baseline = canvas.size.y - canvas.barHeight - canvas.units(40.f);

    canvas.pool({canvas.size.x * 0.5f, canvas.size.y},
                {canvas.size.x * 0.28f, canvas.units(130.f)},
                0.45f * ready);
    canvas.text(gamepad ? "press back to play again" : "press R to play again",
                {canvas.size.x * 0.5f, baseline},
                Align::Centre,
                {.size = 14.f, .weight = 500, .tracking = 3.f},
                withAlpha(ivory, ready * pulse));
}
} // namespace Litho::HUD
