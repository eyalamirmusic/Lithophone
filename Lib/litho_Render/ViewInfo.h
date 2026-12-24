#pragma once

#include <EACPModels/Scene/SceneCamera.h>

namespace Litho::Render
{
// The matrices a frame is drawn with, without the temporal jitter: depth is 0 at
// the near plane and 1 at the far one, so
// inverseViewProjection * (ndc.x, ndc.y, depth, 1) divided by its w is the world
// position.
struct ViewInfo
{
    static ViewInfo
        from(const EACPModels::SceneCamera& camera, int width, int height);

    eacp::Maths::Mat4 view;
    eacp::Maths::Mat4 projection;
    eacp::Maths::Mat4 viewProjection;
    eacp::Maths::Mat4 inverseViewProjection;
    eacp::Maths::Vec3 eye;
    float nearPlane = 0.f;
    float farPlane = 0.f;
    float verticalFov = 0.f;
    int width = 0;
    int height = 0;
};
} // namespace Litho::Render
