#include "ViewInfo.h"

#include <algorithm>

namespace Litho::Render
{
ViewInfo ViewInfo::from(const EACPModels::SceneCamera& camera, int width, int height)
{
    auto result = ViewInfo {};
    result.width = std::max(width, 1);
    result.height = std::max(height, 1);

    auto aspect =
        static_cast<float>(result.width) / static_cast<float>(result.height);
    result.view = camera.view;
    result.projection = camera.projection(aspect);
    result.viewProjection = result.projection * result.view;
    result.inverseViewProjection = result.viewProjection.inverted();
    result.eye = camera.eye;
    result.nearPlane = camera.nearPlane;
    result.farPlane = camera.farPlane;
    result.verticalFov = camera.verticalFov;
    return result;
}
} // namespace Litho::Render
