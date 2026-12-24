#pragma once

#include <litho_Core/Maths.h>

#include <optional>

namespace Litho::Camera
{
struct Focus
{
    std::optional<Vec3> point;
    float weight = 0.f;
};
} // namespace Litho::Camera
