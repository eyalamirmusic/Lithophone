#include "Elements.h"

namespace Litho::HUD
{
namespace
{
constexpr auto pipSpacing = 54.f;
constexpr auto pipRadius = 8.5f;
constexpr auto rippleTime = 0.85f;
constexpr auto drainTime = 0.75f;

// How bright a note already sung stays while the rest of the phrase plays.
constexpr auto heardFill = 0.62f;

bool showsTracker(const State& state)
{
    return state.screen == Screen::Playing && state.phraseLength > 0
           && (state.prompt == Prompt::Listen || state.prompt == Prompt::YourTurn
               || state.prompt == Prompt::TryAgain
               || state.prompt == Prompt::RoundComplete);
}
} // namespace

void PhraseTracker::ripple(Pip& pip, float kick)
{
    pip.sinceRipple = 0.f;
    pip.swell.velocity += kick;
}

void PhraseTracker::update(const State& state, float dt)
{
    auto showing = showsTracker(state);
    presence.update(showing, dt);

    auto count = (std::size_t) std::max(state.phraseLength, 0);

    // A leaving row keeps its pips until it is gone.
    if (showing && pips.size() != count)
    {
        pips.assign(count, {});
        lastProgress = 0;
        heard = 0;
        lastSinging = -1;
    }

    auto entered = state.prompt != lastPrompt;
    lastPrompt = state.prompt;

    if (state.wrongPulse)
    {
        draining = drainTime;
        error = 1.f;
        shake.velocity += 480.f;
    }

    draining = std::max(draining - dt, 0.f);
    error = std::max(error - dt * 0.75f, 0.f);
    shake.step(0.f, dt, 5.5f, 0.16f);

    auto complete = state.prompt == Prompt::RoundComplete;
    auto answering = state.prompt == Prompt::YourTurn;
    auto singing = !answering && !complete;

    if (entered || state.singingIndex < lastSinging)
        heard = 0;

    if (state.singingIndex >= 0)
    {
        heard = std::max(heard, state.singingIndex + 1);

        if (state.singingIndex != lastSinging
            && state.singingIndex < (int) pips.size())
            ripple(pips[(std::size_t) state.singingIndex], 9.f);

        lastSinging = state.singingIndex;
    }
    else if (entered)
        lastSinging = -1;

    awaited = answering && draining <= 0.f ? state.progress : -1;

    for (auto i = 0; i < (int) pips.size(); ++i)
    {
        auto& pip = pips[(std::size_t) i];
        auto sung = singing && i == state.singingIndex;
        auto wasSung = singing && i < heard;
        auto answered = complete || (answering && i < state.progress);
        auto lit = draining <= 0.f && (sung || wasSung || answered);

        if (lit && i < (int) state.noteColours.size())
            pip.colour = displayed(state.noteColours[(std::size_t) i]);

        if (answering && lit && !pip.lit && i >= lastProgress)
            ripple(pip, 13.f);

        if (complete && entered)
            pip.rippleIn = 0.15f + 0.1f * (float) i;

        if (pip.rippleIn > 0.f)
        {
            pip.rippleIn -= dt;

            if (pip.rippleIn <= 0.f)
                ripple(pip, 11.f);
        }

        auto target = !lit ? 0.f : singing && !sung ? heardFill : 1.f;
        auto quick = target > pip.fill.value;
        pip.fill.step(target, dt, quick ? 4.2f : 2.4f, quick ? 0.5f : 1.f);
        pip.swell.step(sung ? 0.18f : 0.f, dt, 3.4f, 0.32f);
        pip.sinceRipple += dt;
        pip.lit = lit;
    }

    lastProgress = answering ? state.progress : 0;
}

void PhraseTracker::draw(Canvas& canvas)
{
    if (pips.empty() || presence.isGone(1.f))
        return;

    auto count = (float) pips.size();
    auto place = placePhrase(canvas);
    auto y = canvas.bottom() - canvas.units(66.f) * place.growth - place.lift;
    auto middle = canvas.middle() + canvas.units(shake.value);
    auto spacing = std::min(canvas.units(pipSpacing) * place.growth,
                            canvas.roomAcross() / count);

    for (auto i = 0; i < (int) pips.size(); ++i)
    {
        const auto& pip = pips[(std::size_t) i];
        auto delay = 0.06f * (float) i;
        auto in = presence.entered(delay, 0.55f);
        auto alpha = easeInOut(in) * (1.f - easeInOut(presence.left(delay, 0.5f)));

        if (alpha <= 0.f)
            continue;

        auto at = Point {middle + spacing * ((float) i - (count - 1.f) * 0.5f),
                         y + canvas.units(10.f) * (1.f - easeOut(in))};
        auto fill = std::max(pip.fill.value, 0.f);
        auto shown = std::min(fill, 1.f);
        auto radius = canvas.units(pipRadius) * place.growth
                      * std::max(1.f + 0.75f * pip.swell.value, 0.6f);

        auto waiting =
            i == awaited ? breathe(canvas.time, 1.5f) * (1.f - shown) : 0.f;
        auto hollow =
            blend(withAlpha(ivory, std::lerp(0.62f, 0.8f, canvas.daylight)),
                  Color {1.f, 0.42f, 0.36f, 0.95f},
                  easeInOut(1.4f * error));

        auto halo = radius * 4.6f;
        canvas.shapes.glow(at,
                           {halo, halo},
                           withAlpha({1.f, 0.3f, 0.24f, 1.f},
                                     0.5f * easeInOut(error) * alpha));
        canvas.shapes.glow(
            at, {halo, halo}, withAlpha(pip.colour, 0.55f * shown * shown * alpha));

        if (pip.sinceRipple < rippleTime)
        {
            auto t = pip.sinceRipple / rippleTime;
            auto spread = radius * (1.f + 2.1f * easeOut(t));
            auto fading = (1.f - t) * (1.f - t);
            canvas.shapes.ring(at,
                               spread,
                               canvas.units(std::lerp(2.6f, 0.8f, t)),
                               withAlpha(pip.colour, 0.9f * fading * alpha));
        }

        auto rim = blend(hollow, pip.colour, shown);
        rim.a = std::min(rim.a + 0.38f * waiting, 1.f);
        canvas.shapes.ring(at,
                           radius + canvas.units(1.6f * waiting),
                           std::max(canvas.units(1.7f), canvas.pixel()),
                           withAlpha(rim, alpha));

        auto core = radius * std::min(fill, 1.25f) * 0.97f;
        auto hot = std::max(0.f, 1.f - pip.sinceRipple / 0.5f);
        canvas.shapes.disc(
            at,
            core,
            withAlpha(blend(pip.colour, ivory, 0.12f + 0.6f * hot * hot),
                      alpha * std::min(shown * 1.6f, 1.f)));
    }
}
} // namespace Litho::HUD
