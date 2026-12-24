#include "Stones.h"

#include "HeartStone.h"
#include "LooseRocks.h"
#include "Paving.h"
#include "SingingStone.h"

#include <litho_Core/Random.h>

namespace Litho::Stones
{
Content build(const Settings& settings)
{
    auto content = Content {};
    auto& model = content.model;
    auto materials = addMaterials(model, settings.seed, settings.textureSize);

    auto stones = std::array<BuiltStone, Layout::stoneCount> {};
    auto pavements =
        std::array<Kit::Vector<Kit::Primitive>, Layout::stoneCount> {};
    auto heart = BuiltHeart {};

    Kit::parallelRanges(
        Layout::stoneCount + 1,
        [&](int begin, int end)
        {
            for (auto i = begin; i < end; ++i)
            {
                if (i == Layout::heartIndex)
                {
                    heart = buildHeart(
                        materials, settings.seed, settings.occlusionRays);
                    continue;
                }

                auto place = (std::size_t) i;
                stones[place] = buildSingingStone(Litho::stones()[place],
                                                  materials,
                                                  settings.seed,
                                                  settings.occlusionRays);
                pavements[place] =
                    makePavement(materials.glyphs[place],
                                 materials,
                                 hash(i, 17, settings.seed));
            }
        });

    auto add = [&](const std::string& name,
                   Kit::Vector<Kit::Primitive> primitives,
                   const TRS& place)
    {
        auto mesh = Kit::addMesh(model, name, std::move(primitives));
        Kit::addNode(model, name, place, -1, mesh);
    };

    for (auto i = std::size_t {0}; i < stones.size(); ++i)
    {
        auto& desc = stones[i].desc;
        auto place = TRS {.translation = desc.basePosition,
                          .rotation = Quat::fromAxisAngle({0, 1, 0}, desc.yaw)};
        add("stone." + std::to_string(i), std::move(stones[i].primitives), place);
        add("flagstones." + std::to_string(i), std::move(pavements[i]), place);
        content.stones[i] = std::move(desc);
    }

    add("heart",
        std::move(heart.primitives),
        {.translation = heart.desc.basePosition});
    content.heart = std::move(heart.desc);
    content.rocks = addLooseRocks(model, materials.rock, settings.seed);
    return content;
}
} // namespace Litho::Stones
