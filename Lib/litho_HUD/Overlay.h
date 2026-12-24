#pragma once

#include "State.h"

#include <eacp/GPU/GPU.h>

#include <memory>

namespace Litho::HUD
{
// The whole interface, drawn over the finished picture. Create it once the GPU
// device is up; update it every frame and draw it after the scene renderer.
class Overlay
{
public:
    Overlay();
    ~Overlay();

    void update(const State& state, float dt);

    // Opens its own pass on the drawable. The size is in points, the scale in
    // device pixels per point.
    void draw(eacp::GPU::Frame& frame, eacp::Graphics::Point size, float scale);

    // Into an open pass, drawing in the given format.
    void draw(eacp::GPU::RenderPass& pass,
              eacp::GPU::PixelFormat format,
              eacp::Graphics::Point size,
              float scale);

    // Of the pass drawn into; 1 by default.
    void setSampleCount(int count);

private:
    struct Parts;
    std::unique_ptr<Parts> parts;
};
} // namespace Litho::HUD
