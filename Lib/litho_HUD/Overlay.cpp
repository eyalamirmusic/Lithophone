#include "Overlay.h"
#include "Elements.h"

namespace Litho::HUD
{
struct Overlay::Parts
{
    Canvas canvas;
    Letterbox letterbox;
    TitleCard title;
    EndCard end;
    PhraseTracker tracker;
    PromptLine prompt;
    RoundMarks rounds;
    ControlHints hints;
    int sampleCount = 1;
};

Overlay::Overlay()
    : parts(std::make_unique<Parts>())
{
}

Overlay::~Overlay() = default;

void Overlay::setSampleCount(int count)
{
    parts->sampleCount = count;
}

void Overlay::update(const State& state, float dt)
{
    // A stall must not skip an animation.
    dt = std::clamp(dt, 0.f, 0.1f);

    parts->canvas.time = state.time;
    parts->canvas.daylight = std::clamp(state.daylight, 0.f, 1.f);
    parts->letterbox.update(state, dt);
    parts->title.update(state, dt);
    parts->end.update(state, dt);
    parts->tracker.update(state, dt);
    parts->prompt.update(state, dt);
    parts->rounds.update(state, dt);
    parts->hints.update(state, dt);
}

void Overlay::draw(eacp::GPU::Frame& frame, eacp::Graphics::Point size, float scale)
{
    auto keepPicture = eacp::GPU::RenderPassDescriptor {};
    keepPicture.clear = false;
    keepPicture.label = "HUD";
    auto pass = frame.beginPass(keepPicture);
    draw(pass, eacp::GPU::pixelFormatFor(frame.drawableFormat()), size, scale);
}

void Overlay::draw(eacp::GPU::RenderPass& pass,
                   eacp::GPU::PixelFormat format,
                   eacp::Graphics::Point size,
                   float scale)
{
    auto& canvas = parts->canvas;
    canvas.begin(size, scale, parts->sampleCount);
    canvas.barHeight = parts->letterbox.heightFor(canvas);

    parts->hints.draw(canvas);
    parts->rounds.draw(canvas);

    // The prompt shades the bottom of the screen, so the tracker comes after it.
    parts->prompt.drawShade(canvas);
    parts->tracker.draw(canvas);
    parts->title.draw(canvas);
    parts->end.draw(canvas);

    // Over the soft shading, which would tint the bars.
    parts->letterbox.draw(canvas);
    parts->prompt.drawWords(canvas, parts->letterbox.amount());

    canvas.flush(pass, format);
}
} // namespace Litho::HUD
