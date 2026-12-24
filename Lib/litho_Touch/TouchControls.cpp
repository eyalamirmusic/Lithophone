#include "TouchControls.h"

#include <algorithm>
#include <utility>

namespace Litho::Touch
{
namespace
{
// Of the stick's radius.
constexpr auto deadzone = 0.12f;

bool isSame(const Vec2& a, const Vec2& b)
{
    return a.x == b.x && a.y == b.y;
}

bool isSame(const Insets& a, const Insets& b)
{
    return a.left == b.left && a.top == b.top && a.right == b.right
           && a.bottom == b.bottom;
}

bool isLandscape(const Vec2& size)
{
    return size.x > size.y;
}
} // namespace

void TouchControls::setLayout(const Vec2& newSize, const Insets& safeInsets)
{
    if (isSame(size, newSize) && isSame(insets, safeInsets))
        return;

    // A browser's bars come and go during a drag, which must not end it.
    if (isLandscape(size) != isLandscape(newSize))
        letGoOfAll();

    size = newSize;
    insets = safeInsets;
    layout = makeLayout(size, insets);

    if (auto* finger = holderOf(Role::Stick))
        trailStick(finger->position);
}

void TouchControls::setMode(Mode newMode)
{
    if (mode == newMode)
        return;

    if (mode == Mode::Title || newMode == Mode::Title)
        letGoOfAll();

    mode = newMode;

    if (mode != Mode::Ended)
        for (auto& finger: fingers)
            if (finger.role == Role::Restart)
                finger.role = Role::None;
}

void TouchControls::began(int id, const Vec2& position)
{
    // Its end went missing.
    forget(id);

    auto role = roleAt(position);

    if (role != Role::Tap && holderOf(role) != nullptr)
        role = Role::None;

    fingers.push_back({id, role, position});

    if (role == Role::Stick)
    {
        stickBase = keptInside(layout, {position, layout.restingStick.radius});
        trailStick(position);
    }

    if (isButton(role))
        press(role);
}

void TouchControls::moved(int id, const Vec2& position)
{
    auto* finger = find(id);

    if (finger == nullptr)
        return;

    auto drag = position - finger->position;
    finger->position = position;

    if (finger->role == Role::Stick)
        trailStick(position);
    else if (isLooking(*finger))
        pending.look = pending.look + Vec2 {drag.x, -drag.y} * layout.lookPerPoint;
}

void TouchControls::ended(int id)
{
    auto* finger = find(id);

    if (finger == nullptr)
        return;

    if (finger->role == Role::Tap)
        pending.start = true;

    forget(id);
}

void TouchControls::cancelAll()
{
    fingers.clear();
    pending = {};
}

Actions TouchControls::take()
{
    auto result = std::exchange(pending, {});
    result.move = move();
    return result;
}

Visuals TouchControls::visuals() const
{
    auto isPlayable = mode != Mode::Title;
    auto button = [&](const Circle& circle, Role role, bool visible)
    {
        return ButtonVisual {.center = circle.center,
                             .radius = circle.radius,
                             .held = holderOf(role) != nullptr,
                             .visible = visible};
    };

    auto result = Visuals {};
    result.jump = button(layout.jump, Role::Jump, isPlayable);
    result.strike = button(layout.strike, Role::Strike, isPlayable);
    result.restart = button(layout.restart, Role::Restart, mode == Mode::Ended);

    auto& stick = result.stick;
    stick.visible = isPlayable;
    stick.active = holderOf(Role::Stick) != nullptr;
    stick.base = stick.active ? stickBase : layout.restingStick.center;
    stick.knob = stick.base + stickOffset();
    stick.radius = layout.restingStick.radius;
    return result;
}

bool TouchControls::isButton(Role role)
{
    return role == Role::Jump || role == Role::Strike || role == Role::Restart;
}

TouchControls::Finger* TouchControls::find(int id)
{
    auto found = std::find_if(fingers.begin(),
                              fingers.end(),
                              [&](const auto& finger) { return finger.id == id; });
    return found == fingers.end() ? nullptr : &*found;
}

void TouchControls::forget(int id)
{
    std::erase_if(fingers, [&](const auto& finger) { return finger.id == id; });
}

const TouchControls::Finger* TouchControls::holderOf(Role role) const
{
    auto found =
        std::find_if(fingers.begin(),
                     fingers.end(),
                     [&](const auto& finger) { return finger.role == role; });
    return found == fingers.end() ? nullptr : &*found;
}

TouchControls::Role TouchControls::roleAt(const Vec2& position) const
{
    if (mode == Mode::Title)
        return Role::Tap;

    if (mode == Mode::Ended && isHit(layout.restart, position))
        return Role::Restart;

    if (isHit(layout.jump, position))
        return Role::Jump;

    if (isHit(layout.strike, position))
        return Role::Strike;

    return position.x < layout.stickZoneEnd ? Role::Stick : Role::Look;
}

// A finger on a button looks too, unless another one is there for that.
bool TouchControls::isLooking(const Finger& finger) const
{
    if (auto* looker = holderOf(Role::Look))
        return looker == &finger;

    auto first =
        std::find_if(fingers.begin(),
                     fingers.end(),
                     [](const auto& other) { return isButton(other.role); });
    return first != fingers.end() && &*first == &finger;
}

void TouchControls::press(Role role)
{
    pending.jump = pending.jump || role == Role::Jump;
    pending.strike = pending.strike || role == Role::Strike;
    pending.restart = pending.restart || role == Role::Restart;
}

void TouchControls::letGoOfAll()
{
    for (auto& finger: fingers)
        finger.role = Role::None;
}

// Pulls the base along once the finger is more than the radius away.
void TouchControls::trailStick(const Vec2& finger)
{
    auto radius = layout.restingStick.radius;
    auto offset = finger - stickBase;
    auto away = length(offset);

    if (away > radius)
        stickBase = finger - offset * (radius / away);

    stickBase = keptInside(layout, {stickBase, radius});
}

Vec2 TouchControls::stickOffset() const
{
    auto* finger = holderOf(Role::Stick);

    if (finger == nullptr)
        return {};

    auto offset = finger->position - stickBase;
    auto away = length(offset);
    auto radius = layout.restingStick.radius;
    return away > radius ? offset * (radius / away) : offset;
}

Vec2 TouchControls::move() const
{
    auto offset = stickOffset();
    auto away = length(offset);
    auto tilt = away / std::max(layout.restingStick.radius, 1.f);

    if (tilt <= deadzone)
        return {};

    auto amount = saturate((tilt - deadzone) / (1.f - deadzone));
    return Vec2 {offset.x, -offset.y} * (amount / away);
}
} // namespace Litho::Touch
