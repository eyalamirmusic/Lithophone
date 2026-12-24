#include "ScreenProgram.h"

#include <EACPModelsBlocks/Program/VectorPacking.h>

#include <algorithm>

namespace Litho::FX
{
using namespace eacp::GPU;
using EACPModels::Blocks::withW;

Vec4 screenBoundsOf(const Mat4& viewProjection, const Vec3& low, const Vec3& high)
{
    constexpr auto nearest = 0.05f;
    auto bounds = Vec4 {1.f, 1.f, -1.f, -1.f};

    for (auto index = 0; index < 8; ++index)
    {
        auto corner = Vec4 {(index & 1) != 0 ? high.x : low.x,
                            (index & 2) != 0 ? high.y : low.y,
                            (index & 4) != 0 ? high.z : low.z,
                            1.f};
        auto clip = viewProjection * corner;

        if (clip.w < nearest)
            return fullScreen;

        bounds.x = std::min(bounds.x, clip.x / clip.w);
        bounds.y = std::min(bounds.y, clip.y / clip.w);
        bounds.z = std::max(bounds.z, clip.x / clip.w);
        bounds.w = std::max(bounds.w, clip.y / clip.w);
    }

    return {std::max(bounds.x, -1.f),
            std::max(bounds.y, -1.f),
            std::min(bounds.z, 1.f),
            std::min(bounds.w, 1.f)};
}

bool isEmpty(const Vec4& screenBounds)
{
    return screenBounds.x >= screenBounds.z || screenBounds.y >= screenBounds.w;
}

void ScreenProgram::reflectMembers(ShaderVisitor& visitor)
{
    effect.visit(visitor);
    EACP_GPU_FIELDS(visitor, toRight, toTop)
}

void ScreenProgram::setView(const EACPModels::Blocks::SceneEffectView& view,
                            const RenderPass& pass,
                            const Texture& noise)
{
    effect.set(view, pass.targetWidth(), pass.targetHeight());
    effect.noise = noise;
    toRight = withW(view.lighting.camera.right, 0.f);
    toTop = withW(view.lighting.camera.up, 0.f);
}

Float3 ScreenProgram::placeOnScreen(const Float4& bounds)
{
    auto corner = vertexInput(&Corner::position);
    auto clip = mix(bounds.xy(), bounds.zw(), corner);
    setPosition(float4(clip, 0.f, 1.f));

    return varying(effect.forward.xyz() + toRight.xyz() * clip.x()
                   + toTop.xyz() * clip.y());
}

Float2 ScreenProgram::pixelUv()
{
    return effect.screenUv(fragmentCoordinate().xy());
}

Float ScreenProgram::depthNear(float x, float y)
{
    auto pixel = fragmentCoordinate().xy() + float2(constant(x), y);
    return effect.sceneDepthAt(effect.screenUv(pixel));
}

Float3 ScreenProgram::worldNear(const Float3& ray, float x, float y)
{
    // Clip space runs up while pixels run down.
    auto across = toRight.xyz() * (effect.target.x() * 2.f * x);
    auto down = toTop.xyz() * (effect.target.y() * -2.f * y);
    return effect.eye.xyz() + (ray + across + down) * depthNear(x, y);
}

Float3 ScreenProgram::normalAt(const Float3& ray)
{
    constexpr auto reach = 3.f;
    auto here = worldNear(ray, 0.f, 0.f);

    // The nearer neighbour of each pair is the one on the same surface.
    auto slopeAlong = [&](float x, float y)
    {
        auto ahead = worldNear(ray, x, y) - here;
        auto behind = here - worldNear(ray, -x, -y);
        return select(dot(ahead, ahead) < dot(behind, behind), ahead, behind);
    };

    return normalize(cross(slopeAlong(0.f, reach), slopeAlong(reach, 0.f)));
}

Float ScreenProgram::surfaceDetail()
{
    auto brightnessNear = [&](float x, float y)
    {
        auto pixel = fragmentCoordinate().xy() + float2(constant(x), y);
        auto colour = sampleLevel(effect.sceneImage, effect.screenUv(pixel), 0.f);
        return dot(colour.xyz(), float3(constant(0.25f), 0.6f, 0.15f));
    };

    auto around = (brightnessNear(-7.f, -3.f) + brightnessNear(7.f, 3.f)
                   + brightnessNear(-3.f, 7.f) + brightnessNear(3.f, -7.f))
                  * 0.25f;
    return clamp(
        (brightnessNear(0.f, 0.f) + 0.002f) / (around + 0.002f), 0.6f, 1.5f);
}

Float noiseAt(const Float3& position)
{
    auto cell = floor(position);
    auto inside = position - cell;
    auto blend = inside * inside * (3.f - inside * 2.f);

    auto valueAt = [&](float x, float y, float z)
    {
        auto corner = float3(cell.x() + x, cell.y() + y, cell.z() + z);
        auto seed = fract(corner * 0.1031f);
        auto mixed = seed + dot(seed, seed.zyx() + 31.32f);
        return fract((mixed.x() + mixed.y()) * mixed.z());
    };

    auto alongX = [&](float y, float z)
    { return mix(valueAt(0.f, y, z), valueAt(1.f, y, z), blend.x()); };

    auto alongY = [&](float z)
    { return mix(alongX(0.f, z), alongX(1.f, z), blend.y()); };

    return mix(alongY(0.f), alongY(1.f), blend.z());
}
} // namespace Litho::FX
