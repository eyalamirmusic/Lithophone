#pragma once

#include <cmath>

namespace Litho::Camera
{
// Critically damped, solved exactly for a goal that moves in a straight line
// over the step, so the result barely depends on the step size.
template <typename T>
struct Spring
{
    void snap(const T& place)
    {
        value = place;
        goal = place;
        velocity = T {};
    }

    void update(const T& newGoal, float rate, float dt)
    {
        auto goalVelocity = (newGoal - goal) * (1.f / dt);
        auto trail = goalVelocity * (2.f / rate);

        auto offset = value - goal + trail;
        auto drift = velocity - goalVelocity;
        auto push = drift + offset * rate;
        auto decay = std::exp(-rate * dt);

        value = newGoal - trail + (offset + push * dt) * decay;
        velocity = goalVelocity + (drift - push * (rate * dt)) * decay;
        goal = newGoal;
    }

    T value {};
    T velocity {};
    T goal {};
};
} // namespace Litho::Camera
