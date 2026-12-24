#include "ShapeBatch.h"

#include <eacp/GPU/Codegen/Codegen.h>

using namespace eacp::GPU;

namespace Litho::HUD
{
namespace
{
struct Corner
{
    float corner[2];
};

constexpr Corner corners[] = {
    {{-1.f, -1.f}},
    {{1.f, -1.f}},
    {{-1.f, 1.f}},
    {{1.f, -1.f}},
    {{1.f, 1.f}},
    {{-1.f, 1.f}},
};

// Room around a shape for its antialiased edge, in points.
constexpr auto edgeMargin = 2.f;
} // namespace

struct ShapeBatch::Program final : ShaderProgram
{
    Program() { compile(); }

    void define() override
    {
        auto corner = vertexInput(&Corner::corner);
        auto centre = instanceInput(&Shape::centre, 1);
        auto halfSize = instanceInput(&Shape::halfSize, 1);
        auto style = varying(instanceInput(&Shape::style, 1));
        auto colour = varying(instanceInput(&Shape::colour, 1));

        auto offset = corner * (halfSize + edgeMargin);
        auto position = centre + offset;
        auto clipX = position.x() / viewport.x() * 2.0f - 1.0f;
        auto clipY = 1.0f - position.y() / viewport.y() * 2.0f;
        setPosition(float4(clipX, clipY, 0.0f, 1.0f));

        auto p = varying(offset);
        auto extent = varying(halfSize);
        auto radius = style.x();
        auto stroke = style.y();

        auto q = abs(p) - extent + radius;
        auto outside = length(max(q, 0.0f));
        auto inside = min(max(q.x(), q.y()), 0.0f);
        auto filled = outside + inside - radius;
        auto stroked = abs(filled + stroke * 0.5f) - stroke * 0.5f;
        auto distance = mix(filled, stroked, step(0.0001f, stroke));
        auto crisp = clamp(0.5f - distance / pixel, 0.0f, 1.0f);

        auto along = abs(p.x()) / extent.x();
        auto ends = 1.0f - style.z() * smoothstep(0.3f, 1.0f, along);

        auto scaled = p / extent;
        auto falloff = max(1.0f - dot(scaled, scaled), 0.0f);
        auto soft = falloff * falloff * falloff;

        auto coverage = mix(crisp * ends, soft, style.w());

        // Hides the 8-bit steps of a wide, faint glow.
        auto device = varying(position) / pixel;
        auto noise =
            fract(52.9829189f
                  * fract(device.x() * 0.06711056f + device.y() * 0.00583715f));
        auto dithered = coverage * colour.w()
                        + (noise - 0.5f) / 255.0f * style.w() * step(0.002f, soft);

        setFragment(float4(
            colour.x(), colour.y(), colour.z(), clamp(dithered, 0.0f, 1.0f)));
    }

    Uniform<Float2> viewport;

    // One device pixel, in points.
    Uniform<Float> pixel;

    EACP_SHADER(viewport, pixel)
};

ShapeBatch::ShapeBatch() = default;
ShapeBatch::~ShapeBatch() = default;

void ShapeBatch::add(Point centre,
                     Point halfSize,
                     float radius,
                     float stroke,
                     float fade,
                     float glowing,
                     const Color& colour)
{
    if (colour.a <= 0.002f || halfSize.x <= 0.f || halfSize.y <= 0.f)
        return;

    shapes.push_back({{centre.x, centre.y},
                      {halfSize.x, halfSize.y},
                      {radius, stroke, fade, glowing},
                      {colour.r, colour.g, colour.b, colour.a}});
}

void ShapeBatch::rectangle(Point centre,
                           Point halfSize,
                           float radius,
                           const Color& colour)
{
    add(centre, halfSize, radius, 0.f, 0.f, 0.f, colour);
}

void ShapeBatch::outline(
    Point centre, Point halfSize, float radius, float stroke, const Color& colour)
{
    add(centre, halfSize, radius, stroke, 0.f, 0.f, colour);
}

void ShapeBatch::disc(Point centre, float radius, const Color& colour)
{
    add(centre, {radius, radius}, radius, 0.f, 0.f, 0.f, colour);
}

void ShapeBatch::ring(Point centre, float radius, float stroke, const Color& colour)
{
    add(centre, {radius, radius}, radius, stroke, 0.f, 0.f, colour);
}

void ShapeBatch::glow(Point centre, Point halfSize, const Color& colour)
{
    add(centre, halfSize, 0.f, 0.f, 0.f, 1.f, colour);
}

void ShapeBatch::rule(Point centre,
                      float halfWidth,
                      float stroke,
                      const Color& colour)
{
    add(centre, {halfWidth, stroke * 0.5f}, 0.f, 0.f, 1.f, 0.f, colour);
}

void ShapeBatch::flush(RenderPass& pass,
                       PixelFormat format,
                       int sampleCount,
                       Point viewport,
                       float scale)
{
    if (shapes.empty())
        return;

    if (program == nullptr)
        program = std::make_unique<Program>();

    if (preparedSamples != sampleCount || preparedFormat != format)
    {
        program->prepare(sampleCount,
                         false,
                         PrimitiveTopology::Triangles,
                         BlendMode::AlphaBlendOntoTransparent,
                         format);
        program->setVertices(corners);
        preparedSamples = sampleCount;
        preparedFormat = format;
    }

    program->viewport = eacp::Maths::Vec2 {viewport.x, viewport.y};
    program->pixel = 1.f / scale;
    program->setInstances(1, shapes.data(), (int) shapes.size());
    pass.drawInstanced(*program, (int) shapes.size());
    shapes.clear();
}
} // namespace Litho::HUD
