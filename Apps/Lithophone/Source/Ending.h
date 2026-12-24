#pragma once

#include "GameState.h"

namespace Litho
{
// How long the end card stands once play is free, while the view goes back to Pip:
// until he is on the move again, but long enough to be read.
class Ending
{
public:
    static constexpr auto longest = 9.f;

    void step(const Snapshot& now)
    {
        const auto& progress = now.progress;

        if (progress.phase != Game::Phase::FreePlay)
        {
            isOver = false;
            return;
        }

        auto velocity = now.pip.velocity;
        velocity.y = 0.f;

        auto isBusy = length(velocity) > 0.5f || now.pip.isSwinging();
        isOver = isOver || progress.phaseTime > longest
                 || (progress.phaseTime > shortest && isBusy);
    }

    bool isShown(const Snapshot& now) const
    {
        return now.progress.phase == Game::Phase::FreePlay && !isOver;
    }

private:
    static constexpr auto shortest = 4.f;

    bool isOver = false;
};
} // namespace Litho
