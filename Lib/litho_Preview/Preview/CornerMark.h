#pragma once

#include <EACPModelsBlocks/EACPModelsBlocks.h>

struct CornerMarkProgram;

// A solid rectangle over the finished picture, in display colour.
class CornerMark
{
public:
    CornerMark();
    ~CornerMark();

    void drawOver(eacp::GPU::Frame& frame);

private:
    EACPModels::Blocks::PipelinePrograms<CornerMarkProgram> program;
};
