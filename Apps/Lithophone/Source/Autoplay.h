#pragma once

#include "AutoplayDetours.h"
#include "PhysicsSetup.h"

#include <string>
#include <utility>

namespace Litho
{
// Plays the game through the same Controls a person would.
class Autoplay
{
public:
    // Debug: destination is pool or chimes, to go there instead of playing.
    explicit Autoplay(const Bosses& bossesToUse, std::string destinationToUse = {})
        : bosses(bossesToUse)
        , destination(std::move(destinationToUse))
    {
    }

    // On the way to finishing the game, tries out everything that makes a sound.
    void takeDetours() { detours.enable(); }

    Controls step(const Snapshot& now, float cameraYaw, float dt);

private:
    void follow(const AutoplayDetours::Wish& wish,
                const Snapshot& now,
                Controls& controls);
    void answer(const Snapshot& now, int stone, Controls& controls);
    void waitForTheCall(const Snapshot& now);
    void visit(const Snapshot& now, Controls& controls);
    void goTo(const Vec2& place, const PipState& pip);
    void freeItself(const PipState& pip, Controls& controls, float dt);

    Bosses bosses;
    std::string destination;
    AutoplayDetours detours;

    // The way to run in world x and z, or zero.
    Vec2 heading;

    float clock = 0.f;
    float sinceStrike = 0.f;
    float stuckFor = 0.f;
    float escapingFor = 0.f;
    float escapeSide = 1.f;
    int strikes = 0;
};
} // namespace Litho
