#pragma once

#include "GameState.h"

#include <optional>

namespace Litho
{
// What the bot does besides answering well, so that one session holds every sound:
// a wrong note, a strike on the ground, jumps, a wade, a kicked rock and the chimes.
class AutoplayDetours
{
public:
    // Where the bot should be instead of at its next stone.
    struct Wish
    {
        // A stone to strike, or a place to run to, or a way to run.
        std::optional<int> stone;
        std::optional<Vec2> place;
        Vec2 heading;
        bool strike = false;
    };

    void enable() { enabled = true; }

    std::optional<Wish> step(const Snapshot& now, float dt);

    // He can jump on the way to a stone just as well.
    bool takeJump();

private:
    void begin(const Snapshot& now);
    void finish();
    Wish wade(const Snapshot& now);
    Wish kick(const Snapshot& now);
    Wish ringTheChimes(const Snapshot& now);
    Wish strikeTheGround();
    int nearestWrongStone(const Snapshot& now) const;

    bool enabled = false;
    bool isUnderWay = false;
    bool jumpWanted = false;
    int next = 0;

    float time = 0.f;

    // Since he arrived where the detour led, or -1 on the way.
    float arrivedFor = -1.f;
    bool hasActed = false;
    int target = 0;
    Vec2 start;
};
} // namespace Litho
