#include "TouchReader.h"

#include <utility>

namespace Litho
{
namespace
{
bool isIdle(const Controls& controls)
{
    return length(controls.move) == 0.f && length(controls.look) == 0.f
           && !controls.jump && !controls.strike && !controls.start
           && !controls.restart;
}
} // namespace

TouchReader::TouchReader()
    : usingTouch(eacp::Graphics::primaryPointerIsTouch())
{
}

void TouchReader::handle(const eacp::Graphics::TouchEvent& event)
{
    using eacp::Graphics::TouchPhase;

    auto position = Vec2 {event.pos.x, event.pos.y};

    switch (event.phase)
    {
        case TouchPhase::Began:
            fingers.began(event.id, position);
            break;
        case TouchPhase::Moved:
            fingers.moved(event.id, position);
            break;
        case TouchPhase::Ended:
            fingers.ended(event.id);
            break;
        case TouchPhase::Cancelled:
            // The system took the gesture over, not the player: nobody tapped.
            fingers.cancelAll();
            return;
    }

    wasTouched = true;
}

void TouchReader::addTo(Controls& controls,
                        const eacp::Graphics::View& view,
                        Touch::Mode mode)
{
    if (std::exchange(wasTouched, false))
        usingTouch = true;
    else if (!isIdle(controls))
        usingTouch = false;

    auto bounds = view.getLocalBounds();
    auto insets = view.getSafeAreaInsets();
    fingers.setLayout({bounds.w, bounds.h},
                      {.left = insets.left,
                       .top = insets.top,
                       .right = insets.right,
                       .bottom = insets.bottom});
    fingers.setMode(mode);

    auto actions = fingers.take();

    if (length(actions.move) > length(controls.move))
        controls.move = actions.move;

    controls.look = controls.look + actions.look;
    controls.jump = controls.jump || actions.jump;
    controls.strike = controls.strike || actions.strike;
    controls.start = controls.start || actions.start;
    controls.restart = controls.restart || actions.restart;
    controls.usingTouch = usingTouch;
    controls.touch = fingers.visuals();
    controls.safeInsets = insets;
}
} // namespace Litho
