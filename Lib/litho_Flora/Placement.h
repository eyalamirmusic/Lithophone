#pragma once

#include "Strands.h"

#include <functional>
#include <string>

namespace Litho::Flora
{
// Rooted on the ground and square to it.
TRS standing(float x, float z, float yaw, float scale);

// One candidate in each cell of a jittered grid over the hollow, in a fixed
// order.
void scatterOver(float radius,
                 float spacing,
                 Random& random,
                 const std::function<void(float x, float z)>& visit);

// How far from the nearest line between a stone and the Heart, on the stones'
// side of the pool's middle; large elsewhere.
float distanceToLane(float x, float z);

// Drops random places until at most `limit` are left.
void thin(Vector<TRS>& places, int limit, Random& random);

// Draws the mesh at every place from nodes called name.<sector>, one for each
// square sector that holds any, so the renderer can skip whole sectors.
void addPlanted(Model& model,
                const std::string& name,
                int meshIndex,
                const Vector<TRS>& places,
                float sectorSize = 10.f);
} // namespace Litho::Flora
