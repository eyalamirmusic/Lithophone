#pragma once

#include "GameState.h"

#include <litho_Physics/World.h>

#include <map>
#include <string>

namespace Litho
{
// Debug: what the simulation cost and did over a whole run.
class PhysicsReport
{
public:
    void stepped(double milliseconds);
    void hit(const Impact& impact);

    void print(const Physics::World& world,
               const std::vector<Pose>& rocksAtStart,
               const std::vector<Pose>& rocksNow) const;

private:
    struct Hits
    {
        int count = 0;
        float fastest = 0.f;
        float hardest = 0.f;
    };

    double total = 0.0;
    double worst = 0.0;
    int steps = 0;
    std::map<std::string, Hits> hits;
};
} // namespace Litho
