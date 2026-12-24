#include "CornerMark.h"

using namespace EACPModels;
using namespace eacp::GPU;

namespace
{
struct MarkVertex
{
    Vec2 position;
};

// In clip space, y up: the top left corner.
constexpr MarkVertex markCorners[] = {{{-0.97f, 0.95f}},
                                      {{-0.85f, 0.95f}},
                                      {{-0.85f, 0.88f}},
                                      {{-0.97f, 0.88f}}};
constexpr std::uint16_t markIndices[] = {0, 1, 2, 0, 2, 3};
} // namespace

struct CornerMarkProgram final : Blocks::ComposedProgram
{
    CornerMarkProgram() { compile(); }

    void reflectMembers(ShaderVisitor& visitor) override
    {
        EACP_GPU_FIELDS(visitor, colour)
    }

    void define() override
    {
        setPosition(float4(vertexInput(&MarkVertex::position), 0.f, 1.f));
        setFragment(colour);
    }

    Uniform<Float4> colour;
};

CornerMark::CornerMark() = default;
CornerMark::~CornerMark() = default;

void CornerMark::drawOver(Frame& frame)
{
    auto pipeline = RenderPipelineDescriptor {};
    pipeline.colorFormat = pixelFormatFor(frame.drawableFormat());
    pipeline.sampleCount = 1;
    pipeline.cullMode = CullMode::None;
    pipeline.blendMode = BlendMode::AlphaBlend;
    pipeline.depth = false;

    auto setUp = [](CornerMarkProgram& made)
    {
        made.setVertices(markCorners);
        made.setIndices(markIndices);
    };

    if (!program.prepare(pipeline, setUp))
        return;

    program->colour = Vec4 {1.f, 0.55f, 0.12f, 1.f};

    auto keepPicture = RenderPassDescriptor {};
    keepPicture.clear = false;
    keepPicture.label = "HUD";
    auto pass = frame.beginPass(keepPicture);
    pass.draw(*program);
}
