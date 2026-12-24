#include "Assembly.h"

#include <cmath>

namespace Litho::Character
{
using eacp::Maths::pi;
using eacp::Maths::twoPi;

namespace
{
void addHandle(Assembly& pip)
{
    auto& d = dimensions;
    auto butt = -d.malletButt;
    auto radius = d.malletHandleRadius;
    auto handle = turned({{0.f, butt - 0.004f},
                          {0.0125f, butt - 0.001f},
                          {0.0175f, butt + 0.007f},
                          {0.0145f, butt + 0.016f},
                          {0.0095f, butt + 0.022f},
                          {radius - 0.0005f, butt + 0.034f},
                          {radius - 0.0005f, 0.045f},
                          {radius + 0.0020f, 0.062f, true},
                          {radius + 0.0032f, 0.067f},
                          {radius + 0.0020f, 0.072f, true},
                          {radius - 0.0020f, 0.080f},
                          {radius - 0.0005f, 0.130f},
                          {radius + 0.0022f, 0.185f},
                          {radius + 0.0005f, d.malletHeadOffset, true},
                          {0.f, d.malletHeadOffset, true}},
                         16);
    pip.add(Joint::Mallet, Look::Wood, handle);

    // The grip: a strap wound round and round, each turn over the last.
    auto wrap = Vector<PathPoint> {};
    constexpr auto turns = 9;
    constexpr auto from = -0.024f;
    constexpr auto to = 0.050f;

    for (auto step = 0; step <= turns * 8; ++step)
    {
        auto share = (float) step / (float) (turns * 8);
        auto angle = twoPi * (float) step / 8.f;
        wrap.add({{std::sin(angle) * 0.0125f,
                   from + (to - from) * share,
                   std::cos(angle) * 0.0125f},
                  0.0027f,
                  0.f});
    }

    pip.add(Joint::Mallet, Look::Leather, finger(wrap, {0.f, 1.f, 0.f}, 1.70f, 8, 1));

    auto ferrule = turned({{radius, 0.170f, true},
                           {0.0185f, 0.170f, true},
                           {0.0185f, 0.176f, true},
                           {0.0165f, 0.179f, true},
                           {0.0175f, 0.192f, true},
                           {0.0230f, 0.199f, true},
                           {0.0260f, 0.215f, true},
                           {0.f, 0.215f, true}},
                          28);
    pip.add(Joint::Mallet, Look::Brass, ferrule);
}

void addMalletHead(Assembly& pip)
{
    auto& d = dimensions;
    auto radius = d.malletHeadRadius;
    auto half = d.malletHeadLength * 0.5f;
    auto place =
        placing(Vec3 {0.f, d.malletHeadOffset, 0.f}, Vec3 {0.f, 0.f, 1.f});

    // Stuffed leather, puffed out between the bands.
    auto pad = turned({{0.f, -half},
                       {radius * 0.45f, -half + 0.0015f},
                       {radius * 0.80f, -half + 0.006f},
                       {radius * 0.97f, -half + 0.017f},
                       {radius * 0.93f, -half + 0.028f, true},
                       {radius * 0.98f, -half + 0.034f},
                       {radius * 1.00f, 0.f},
                       {radius * 0.98f, half - 0.034f},
                       {radius * 0.93f, half - 0.028f, true},
                       {radius * 0.97f, half - 0.017f},
                       {radius * 0.80f, half - 0.006f},
                       {radius * 0.45f, half - 0.0015f},
                       {0.f, half}},
                      36);
    pip.add(Joint::Mallet, Look::Leather, pad, place);

    for (auto end: {-1.f, 1.f})
    {
        auto band = turned({{radius * 0.92f, -0.0050f, true},
                            {radius * 1.035f, -0.0050f, true},
                            {radius * 1.035f, 0.0050f, true},
                            {radius * 0.92f, 0.0050f, true}},
                           36);
        auto shifted = place;
        shifted.translation.z += end * (half - 0.0285f);
        pip.add(Joint::Mallet, Look::Brass, band, shifted);

        // Studs pinning the hide under the band.
        for (auto index = 0; index < 10; ++index)
        {
            auto angle = twoPi * ((float) index + 0.5f) / 10.f;
            auto out = Vec3 {std::sin(angle), std::cos(angle), 0.f};
            pip.add(Joint::Mallet,
                    Look::Brass,
                    stud(0.0034f),
                    placing(shifted.translation + out * (radius * 1.034f), out));
        }
    }

    // Lacing where the hide closes, along the top.
    for (auto stitch = 0; stitch < 6; ++stitch)
    {
        auto z = -0.0225f + 0.009f * (float) stitch;
        auto top = d.malletHeadOffset + radius * 0.985f;
        pip.add(Joint::Mallet,
                Look::Wood,
                tube({{-0.0075f, top - 0.0035f, z - 0.002f},
                      {-0.0030f, top + 0.0012f, z},
                      {0.0030f, top + 0.0012f, z + 0.003f},
                      {0.0075f, top - 0.0035f, z + 0.005f}},
                     0.0014f,
                     6));
    }
}
} // namespace

void addMallet(Assembly& pip)
{
    addHandle(pip);
    addMalletHead(pip);
}
} // namespace Litho::Character
