#include "Elements.h"

namespace Litho::HUD
{
namespace
{
constexpr auto promptStyle =
    Lettering {.size = 23.f, .weight = 500, .tracking = 4.5f};

std::string wordsFor(const State& state)
{
    if (state.screen != Screen::Playing)
        return {};

    switch (state.prompt)
    {
        case Prompt::None:
            return {};
        case Prompt::PressToStart:
            return state.usingTouch     ? "tap to begin"
                   : state.usingGamepad ? "press start"
                                        : "press any key";
        case Prompt::Listen:
            return "listen";
        case Prompt::YourTurn:
            return "your turn";
        case Prompt::TryAgain:
            return "again";
        case Prompt::RoundComplete:
            return "the sun stirs";
        case Prompt::Finale:
            return "sunrise";
        case Prompt::FreePlay:
            return "the stones are yours";
    }

    return {};
}

int roundsDone(const State& state)
{
    if (state.screen == Screen::End || state.prompt == Prompt::Finale
        || state.prompt == Prompt::FreePlay)
        return 3;

    return state.round + (state.prompt == Prompt::RoundComplete ? 1 : 0);
}

constexpr Color markColours[] = {
    {0.98f, 0.52f, 0.50f}, {1.f, 0.67f, 0.38f}, {1.f, 0.85f, 0.46f}};

constexpr auto wordsAboveFoot = 112.f;
constexpr auto notesUnderWords = 63.f;
} // namespace

PhrasePlace placePhrase(Canvas& canvas)
{
    auto style = legible(canvas, promptStyle, 16.f);
    auto place = PhrasePlace {.growth = style.size / promptStyle.size};
    place.wordsHeight =
        canvas.safe.bottom + canvas.units(wordsAboveFoot) * place.growth;

    // As wide as the longest prompt, so that the place is the same for all.
    place.halfWidth = 0.5f
                      * std::min(canvas.measure("the stones are yours", style),
                                 canvas.roomAcross());

    auto under = canvas.units(notesUnderWords) * place.growth;
    auto height = under + canvas.units(style.size);
    auto foot = canvas.size.y - place.wordsHeight + under;

    if (canvas.touch)
        place.lift =
            foot
            - baselineClearOf(
                canvas.controls, {canvas.middle(), foot}, place.halfWidth, height);

    place.wordsHeight += place.lift;
    place.top = foot - place.lift - height;
    return place;
}

void PromptLine::update(const State& state, float dt)
{
    auto words = wordsFor(state);
    auto current = !lines.empty() ? lines.back().words : std::string {};

    if (words != current && (!words.empty() || !lines.empty()))
    {
        auto line = Line {.words = words};
        line.pulses = state.prompt == Prompt::PressToStart;
        line.lifetime = state.prompt == Prompt::FreePlay ? 6.f : 1.0e9f;
        lines.push_back(line);
    }

    for (auto i = std::size_t {0}; i < lines.size(); ++i)
    {
        auto& line = lines[i];
        auto last = i + 1 == lines.size();
        line.presence.update(last && line.presence.age() < line.lifetime, dt);
    }

    shading.update(!lines.empty() && !lines.back().words.empty()
                       && lines.back().presence.isShown(),
                   dt);

    while (lines.size() > 1 && lines.front().presence.isGone(0.8f))
        lines.erase(lines.begin());
}

void PromptLine::drawShade(Canvas& canvas)
{
    auto shaded = easeInOut(shading.entered(0.f, 0.8f))
                  * (1.f - easeInOut(shading.left(0.f, 0.8f)));

    auto place = placePhrase(canvas);
    auto height = canvas.size.y - canvas.bottom()
                  + canvas.units(290.f) * place.growth + place.lift * 1.5f;

    canvas.pool({canvas.size.x * 0.5f, canvas.size.y},
                {canvas.size.x * 0.55f, height},
                0.62f * shaded);
}

void PromptLine::drawWords(Canvas& canvas, float letterbox)
{
    auto place = placePhrase(canvas);
    auto style = legible(canvas, promptStyle, 16.f);
    auto inBar = (canvas.barHeight + canvas.safe.bottom) * 0.5f
                 - canvas.units(8.f) * place.growth;

    // A slim bar can be all system bar: then the words stand on it.
    auto closedBar = letterbox > 0.f ? canvas.barHeight / letterbox : 0.f;

    if (canvas.safe.bottom > 0.f
        && closedBar - canvas.safe.bottom < canvas.units(style.size) * 1.5f)
        inBar = canvas.size.y - canvas.bottom() + canvas.units(style.size) * 0.8f;

    auto baseline =
        canvas.size.y - std::lerp(place.wordsHeight, inBar, easeInOut(letterbox));

    for (const auto& line: lines)
    {
        auto in = line.presence.entered(0.16f, 0.5f);
        auto out = line.presence.left(0.f, 0.32f);
        auto alpha = easeInOut(in) * (1.f - easeInOut(out));

        if (line.words.empty() || alpha <= 0.002f)
            continue;

        auto slide = (1.f - easeOut(in)) * 14.f - easeInOut(out) * 12.f;

        if (line.pulses)
            alpha *= std::lerp(0.45f, 1.f, breathe(line.presence.age(), 2.8f));

        auto at = Point {canvas.middle(), baseline + canvas.units(slide)};
        canvas.text(line.words,
                    at,
                    Align::Centre,
                    fitted(canvas, line.words, style, canvas.roomAcross()),
                    withAlpha(ivory, alpha));
    }
}

void RoundMarks::update(const State& state, float dt)
{
    presence.update(state.screen == Screen::Playing && state.letterbox < 0.5f
                        && state.prompt != Prompt::None
                        && state.prompt != Prompt::PressToStart
                        && state.prompt != Prompt::FreePlay,
                    dt);

    auto done = roundsDone(state);
    current = done < 3 ? done : -1;

    for (auto i = 0; i < 3; ++i)
    {
        auto& mark = marks[(std::size_t) i];
        auto filled = i < done;

        if (filled && !mark.done)
            mark.flash = 1.f;

        mark.done = filled;
        mark.flash = std::max(mark.flash - dt * 0.6f, 0.f);
        mark.fill.step(filled ? 1.f : 0.f, dt, 1.5f, 0.55f);
    }
}

void RoundMarks::draw(Canvas& canvas)
{
    if (presence.isGone(1.f))
        return;

    auto growth = placePhrase(canvas).growth;
    auto y = canvas.top() + canvas.units(44.f);
    auto spacing = canvas.units(46.f) * growth;
    auto half = canvas.units(15.f) * growth;
    auto thick = std::max(canvas.units(2.f) * growth, canvas.pixel());

    for (auto i = 0; i < 3; ++i)
    {
        const auto& mark = marks[(std::size_t) i];
        auto alpha = easeInOut(presence.entered(0.1f * (float) i, 0.7f))
                     * (1.f - easeInOut(presence.left(0.f, 0.6f)));
        auto at = Point {canvas.middle() + spacing * (float) (i - 1), y};
        auto idle = (i == current ? 0.55f + 0.3f * breathe(canvas.time, 3.2f) : 0.4f)
                    + 0.15f * canvas.daylight;
        auto fill = std::max(mark.fill.value, 0.f);
        auto flash = mark.flash * mark.flash;

        for (auto spread: {1.f, 2.5f, 4.f, 6.f, 8.5f})
        {
            auto reach = thick * 0.5f + canvas.units(spread);
            canvas.shapes.rectangle(
                {at.x, at.y + canvas.units(0.6f)},
                {half + canvas.units(spread), reach},
                reach,
                withAlpha(canvas.shadeColour(),
                          std::lerp(0.03f, 0.065f, canvas.daylight) * alpha));
        }

        canvas.shapes.rectangle(
            at, {half, thick * 0.5f}, thick * 0.5f, withAlpha(ivory, idle * alpha));

        if (fill <= 0.01f)
            continue;

        auto length = half * std::min(fill, 1.3f);
        auto weight = thick * (0.5f + 0.35f * std::min(fill, 1.f) + 0.5f * flash);
        auto colour = blend(markColours[i], ivory, 0.5f * flash);

        canvas.shapes.glow(at,
                           {length * 2.1f, canvas.units(15.f + 16.f * flash)},
                           withAlpha(markColours[i], (0.3f + 0.4f * flash) * alpha));
        canvas.shapes.rectangle(
            at, {length, weight}, weight, withAlpha(colour, alpha));
    }
}

void Letterbox::update(const State& state, float dt)
{
    closed.step(std::clamp(state.letterbox, 0.f, 1.f), dt, 0.9f, 1.f);
}

float Letterbox::heightFor(const Canvas& canvas) const
{
    // Down to 2.39:1, or a slim bar on a window that is already wide.
    auto cinematic = (canvas.size.y - canvas.size.x / 2.39f) * 0.5f;
    auto full = std::clamp(cinematic, canvas.size.y * 0.07f, canvas.size.y * 0.13f);
    auto amount = std::clamp(closed.value, 0.f, 1.f);
    return amount < 0.002f ? 0.f : full * amount;
}

void Letterbox::draw(Canvas& canvas)
{
    auto half = canvas.barHeight * 0.5f;

    if (half <= 0.f)
        return;

    for (auto y: {half, canvas.size.y - half})
        canvas.shapes.rectangle({canvas.size.x * 0.5f, y},
                                {canvas.size.x * 0.5f + 4.f, half},
                                0.f,
                                {0.f, 0.f, 0.f, 1.f});
}
} // namespace Litho::HUD
