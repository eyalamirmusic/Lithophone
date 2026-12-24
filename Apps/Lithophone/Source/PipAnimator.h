#pragma once

#include "GameState.h"

#include <optional>
#include <vector>

namespace Litho
{
// Pip's performance: moves his body along with the physics, and acts out what
// happens in the game.
class PipAnimator
{
public:
    static constexpr auto strikeImpactTime = Anim::Animator::strikeImpactTime;

    PipAnimator();

    // Standing there with nothing going on, the same way every time.
    void reset(const Vec3& position, float yaw);

    // Once a step, before step(): looks and moods for where the game stands. He
    // plays to the camera, whose view has this yaw.
    void act(const Progress& progress, float cameraYaw);

    // The mallet's face arrives at the target strikeImpactTime later.
    void strike(const Vec3& target);

    void step(const PipState& body, float dt);

    const PipPose& pose() const { return currentPose; }

    // Of the last step.
    bool strikeLanded() const { return hasLandedStrike; }
    const std::vector<Footfall>& footfalls() const { return currentFootfalls; }

private:
    void enter(Game::Phase phase);
    void turnTo(const Vec3& point);
    void cheer(float time, float cameraYaw);
    void marvel(float time, float cameraYaw);
    void readEvents(const PipState& body, float dt);
    void readPose();

    std::optional<Anim::Animator> animator;
    PipPose currentPose;
    std::vector<Footfall> currentFootfalls;
    bool hasLandedStrike = false;

    std::optional<Vec3> lookAt;
    Vec3 standsAt;
    bool isMoving = false;
    Game::Phase phase = Game::Phase::Title;
    int lastSung = -1;
    float sinceLanding = 1.f;
};
} // namespace Litho
