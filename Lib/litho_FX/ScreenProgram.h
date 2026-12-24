#pragma once

#include <litho_Core/Maths.h>

#include <EACPModelsBlocks/EACPModelsBlocks.h>

// What the effects' shaders share: a rectangle of the screen to shade, and the
// scene's world positions behind it.
namespace Litho::FX
{
struct Corner final
{
    Vec2 position;
};

inline constexpr Corner corners[] = {
    {{0.f, 0.f}}, {{1.f, 0.f}}, {{1.f, 1.f}}, {{0.f, 1.f}}};
inline constexpr std::uint16_t cornerIndices[] = {0, 1, 2, 0, 2, 3};

inline constexpr auto fullScreen = Vec4 {-1.f, -1.f, 1.f, 1.f};

// The rectangle (left, bottom, right, top, in clip space) a box is seen in, or
// all of the screen when the box reaches behind the eye.
Vec4 screenBoundsOf(const Mat4& viewProjection, const Vec3& low, const Vec3& high);
bool isEmpty(const Vec4& screenBounds);

struct ScreenProgram : EACPModels::Blocks::ComposedProgram
{
    void reflectMembers(eacp::GPU::ShaderVisitor& visitor) override;

    void setView(const EACPModels::Blocks::SceneEffectView& view,
                 const eacp::GPU::RenderPass& pass,
                 const eacp::GPU::Texture& noise);

    // Places the rectangle and returns the ray through each pixel, one unit
    // long along the view axis, so eye + ray * depth is the world position.
    eacp::GPU::Float3 placeOnScreen(const eacp::GPU::Float4& bounds);

    eacp::GPU::Float2 pixelUv();

    // As the pixel's own, but offset by so many pixels.
    eacp::GPU::Float depthNear(float x, float y);
    eacp::GPU::Float3 worldNear(const eacp::GPU::Float3& ray, float x, float y);

    // Toward the eye, from the scene's depth over a few pixels.
    eacp::GPU::Float3 normalAt(const eacp::GPU::Float3& ray);

    // How the scene's brightness there compares with its surroundings: what
    // carries the texture of a surface into light added to it.
    eacp::GPU::Float surfaceDetail();

    EACPModels::Blocks::EffectUniforms effect;

    // From the picture's centre to its right and top edges, one unit away.
    eacp::GPU::Uniform<eacp::GPU::Float4> toRight;
    eacp::GPU::Uniform<eacp::GPU::Float4> toTop;
};

// Smooth noise in 0..1 with features one unit across.
eacp::GPU::Float noiseAt(const eacp::GPU::Float3& position);

// Beyond any real surface: where the picture shows sky.
inline constexpr auto skyDepth = 5000.f;

template <typename Program>
bool prepareProgram(EACPModels::Blocks::PipelinePrograms<Program>& program,
                    EACPModels::Blocks::EffectNoise& noise,
                    const eacp::GPU::RenderPipelineDescriptor& pipeline)
{
    if (noise.get() == nullptr)
        return false;

    auto setUp = [](Program& made)
    {
        made.setVertices(corners);
        made.setIndices(cornerIndices);
    };

    return program.prepare(EACPModels::Blocks::effectPipeline(pipeline), setUp);
}
} // namespace Litho::FX
