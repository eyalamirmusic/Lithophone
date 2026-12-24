#pragma once

#include <litho_Preview/Preview.h>

#include <EACPModelsBlocks/EACPModelsBlocks.h>

struct IconMaskProgram;

namespace Litho
{
// The night, the lights and the framing of the app icon. Pip goes in the model
// before this.
void setIconStage(Preview::Scene& scene);

// Cuts the finished picture to the macOS icon shape: a rounded square with
// transparent margins, in the proportions of Apple's icon grid.
class IconMask
{
public:
    IconMask();
    ~IconMask();

    void drawOver(eacp::GPU::Frame& frame);

private:
    EACPModels::Blocks::PipelinePrograms<IconMaskProgram> program;
};
} // namespace Litho
