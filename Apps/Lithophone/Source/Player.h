#pragma once

#include "PhysicsReport.h"
#include "PhysicsSetup.h"
#include "PipAnimator.h"

#include <litho_Physics/World.h>

#include <memory>

namespace Litho
{
// Pip's movement and strikes, and whatever else moves by physics.
class Player
{
public:
    // Reports prints the simulation's cost and contacts at the end.
    explicit Player(const PhysicsSetup& setupToUse, bool reports = false);
    ~Player();

    // Back to the start of the game.
    void reset();

    // Before step(): what Pip's body language goes by.
    void act(const Progress& progress, float cameraYaw)
    {
        animator.act(progress, cameraYaw);
    }

    void step(const Controls& controls, float cameraYaw, float dt);

    const PipState& pip() const { return state; }

    // In the order of the setup.
    const std::vector<Pose>& rocks() const { return currentRocks; }
    const std::vector<Pose>& chimes() const { return currentChimes; }

    // Of the last step.
    const PlayerEvents& events() const { return happened; }

    // For queries, such as the camera's; replaced by reset().
    const Physics::World& physics() const { return *world; }

private:
    void buildWorld();
    void letRocksSettle();
    void readPoses();

    void run(const Controls& controls, float cameraYaw);
    void swing(float dt);
    void shake(const Strike& strike);
    void simulate(float dt);
    void readPip(float dt);
    void wade();
    void animate(float dt);
    void landStrike();
    void collectImpacts();
    Strike aimStrike() const;

    PhysicsSetup setup;
    std::unique_ptr<Physics::World> world;
    Physics::Character* character = nullptr;
    std::vector<Physics::BodyId> rockBodies;
    std::vector<Physics::BodyId> chimeBodies;
    std::vector<float> rockRadii;

    std::vector<Pose> startingRocks;
    std::vector<Pose> currentRocks;
    std::vector<Pose> currentChimes;
    PipState state;
    PlayerEvents happened;

    float strikeWanted = 0.f;
    float cooldown = 0.f;
    float footGap = 0.f;
    bool isWading = false;

    PipAnimator animator;

    // Of the strike under way, until it lands.
    std::optional<Strike> aim;

    std::unique_ptr<PhysicsReport> report;
};
} // namespace Litho
