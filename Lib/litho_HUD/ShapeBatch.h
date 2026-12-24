#pragma once

#include <eacp/GPU/GPU.h>

#include <memory>
#include <vector>

namespace Litho::HUD
{
using eacp::Graphics::Color;
using eacp::Graphics::Point;

// Everything is in points; colours are as displayed, not linear.
struct Shape
{
    float centre[2] {};
    float halfSize[2] {};

    // Corner radius, stroke width (0 fills), and how far the ends of the
    // longer axis fade away (0 to 1), then 1 for a soft elliptical glow.
    float style[4] {};

    float colour[4] {};
};

// Signed-distance shapes, antialiased, in one instanced draw.
class ShapeBatch
{
public:
    ShapeBatch();
    ~ShapeBatch();

    void rectangle(Point centre, Point halfSize, float radius, const Color& colour);
    void outline(Point centre,
                 Point halfSize,
                 float radius,
                 float stroke,
                 const Color& colour);
    void disc(Point centre, float radius, const Color& colour);
    void ring(Point centre, float radius, float stroke, const Color& colour);
    void glow(Point centre, Point halfSize, const Color& colour);

    // A horizontal hairline that fades out at both ends.
    void rule(Point centre, float halfWidth, float stroke, const Color& colour);

    void flush(eacp::GPU::RenderPass& pass,
               eacp::GPU::PixelFormat format,
               int sampleCount,
               Point viewport,
               float scale);

private:
    struct Program;

    void add(Point centre,
             Point halfSize,
             float radius,
             float stroke,
             float fade,
             float glowing,
             const Color& colour);

    std::vector<Shape> shapes;
    std::unique_ptr<Program> program;
    eacp::GPU::PixelFormat preparedFormat {};
    int preparedSamples = 0;
};
} // namespace Litho::HUD
