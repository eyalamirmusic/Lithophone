#include "Controls.h"

#include <eacp/Graphics/Graphics.h>

#include <algorithm>
#include <cmath>
#include <iterator>

namespace Litho
{
namespace
{
using eacp::Graphics::GameInputFrame;
using eacp::Graphics::GamepadAxis;
using eacp::Graphics::GamepadButton;
using eacp::Graphics::GamepadState;
using eacp::Graphics::InputEventType;
using eacp::Graphics::MouseButton;
namespace KeyCode = eacp::Graphics::KeyCode;

constexpr auto mouseTurn = 0.0023f;

// Radians per second at full tilt.
constexpr auto stickTurn = Vec2 {radians(150.f), radians(95.f)};

constexpr auto deadzone = 0.16f;

// Sticks seldom reach a full 1 on the diagonals.
constexpr auto fullTilt = 0.95f;

constexpr auto triggerPressed = 0.45f;
constexpr auto triggerReleased = 0.3f;

// Fine near the centre: the tilt past the deadzone, raised to a power.
Vec2 shaped(const Vec2& stick, float power)
{
    auto tilt = length(stick);

    if (tilt <= deadzone)
        return {};

    auto amount = saturate((tilt - deadzone) / (fullTilt - deadzone));
    return stick * (std::pow(amount, power) / tilt);
}

float axisOf(const GameInputFrame& frame,
             std::uint16_t less,
             std::uint16_t lessToo,
             std::uint16_t more,
             std::uint16_t moreToo)
{
    auto low = frame.isDown(less) || frame.isDown(lessToo);
    auto high = frame.isDown(more) || frame.isDown(moreToo);
    return (high ? 1.f : 0.f) - (low ? 1.f : 0.f);
}

// A shortcut of the system's, such as Cmd+Tab: not for the game.
bool isShortcutHeld(const GameInputFrame& frame)
{
    return frame.isDown(KeyCode::Command) || frame.isDown(KeyCode::RightCommand)
           || frame.isDown(KeyCode::Control) || frame.isDown(KeyCode::RightControl);
}

bool isStartKey(std::uint16_t key)
{
    constexpr std::uint16_t others[] = {KeyCode::Escape,
                                        KeyCode::F,
                                        KeyCode::CapsLock,
                                        KeyCode::Shift,
                                        KeyCode::RightShift,
                                        KeyCode::Control,
                                        KeyCode::RightControl,
                                        KeyCode::Option,
                                        KeyCode::RightOption,
                                        KeyCode::Command,
                                        KeyCode::RightCommand};

    return std::find(std::begin(others), std::end(others), key) == std::end(others);
}

bool startsTheGame(const GameInputFrame& frame, bool isPointerInside)
{
    auto isShortcut = isShortcutHeld(frame);
    auto isStart = [&](const auto& event)
    {
        if (event.type == InputEventType::KeyDown)
            return !isShortcut && isStartKey(event.code);

        // The mouse reports clicks on the title bar and its buttons too.
        if (event.type == InputEventType::MouseDown)
            return isPointerInside;

        return event.type == InputEventType::GamepadDown;
    };

    const auto& events = frame.events();
    return std::any_of(events.begin(), events.end(), isStart);
}

Controls fromKeysAndMouse(const GameInputFrame& frame, bool isPointerInside)
{
    auto result = Controls {};
    result.move = {
        axisOf(
            frame, KeyCode::A, KeyCode::LeftArrow, KeyCode::D, KeyCode::RightArrow),
        axisOf(frame, KeyCode::S, KeyCode::DownArrow, KeyCode::W, KeyCode::UpArrow)};

    if (auto tilt = length(result.move); tilt > 1.f)
        result.move = result.move * (1.f / tilt);

    auto mouse = frame.mouseDelta();
    result.look = {mouse.x * mouseTurn, -mouse.y * mouseTurn};
    result.jump = frame.wasPressed(KeyCode::Space);
    result.strike =
        frame.wasPressed(KeyCode::E) || frame.wasMousePressed(MouseButton::Left);
    result.restart = frame.wasPressed(KeyCode::R);
    result.quit = frame.wasPressed(KeyCode::Escape);
    result.toggleFullscreen =
        frame.wasPressed(KeyCode::F) && !isShortcutHeld(frame);
    result.start = startsTheGame(frame, isPointerInside);
    return result;
}

bool isIdle(const Controls& controls)
{
    return length(controls.move) == 0.f && length(controls.look) == 0.f
           && !controls.jump && !controls.strike;
}
} // namespace

ControlsReader::ControlsReader(eacp::Graphics::Window& window,
                               const eacp::Graphics::View& viewToUse)
    : input(window)
    , view(viewToUse)
{
}

Controls ControlsReader::read(float dt)
{
    const auto& frame = input.snapshot();
    auto result = fromKeysAndMouse(frame, view.isHovering());

    if (!isIdle(result))
        usingGamepad = false;

    auto stillHeld = std::vector<int> {};

    for (const auto& pad: frame.gamepads())
    {
        auto left =
            Vec2 {pad.axis(GamepadAxis::LeftX), pad.axis(GamepadAxis::LeftY)};
        auto right =
            Vec2 {pad.axis(GamepadAxis::RightX), pad.axis(GamepadAxis::RightY)};
        auto move = shaped(left, 1.4f);
        auto look = shaped(right, 2.f);

        auto wasHeld = std::find(heldTriggers.begin(), heldTriggers.end(), pad.id())
                       != heldTriggers.end();
        auto trigger = pad.axis(GamepadAxis::RightTrigger);
        auto isHeld = trigger > (wasHeld ? triggerReleased : triggerPressed);

        if (isHeld)
            stillHeld.push_back(pad.id());

        auto jump = pad.wasPressed(GamepadButton::South);
        auto strike =
            pad.wasPressed(GamepadButton::West) || (isHeld && !wasHeld);

        if (length(move) > length(result.move))
            result.move = move;

        result.look.x += look.x * stickTurn.x * dt;
        result.look.y += look.y * stickTurn.y * dt;
        result.jump = result.jump || jump;
        result.strike = result.strike || strike;
        result.restart = result.restart || pad.wasPressed(GamepadButton::Back);

        // A trigger is an axis: no button press reports it.
        result.start = result.start || strike;

        if (jump || strike || pad.wasPressed(GamepadButton::Start)
            || length(move) > 0.f || length(look) > 0.f)
            usingGamepad = true;
    }

    heldTriggers = std::move(stillHeld);
    result.usingGamepad = usingGamepad;
    return result;
}
} // namespace Litho
