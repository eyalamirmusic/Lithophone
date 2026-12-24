#include "Flora.h"

#include "Accents.h"
#include "Grass.h"
#include "Tree.h"

#include <litho_Kit/Kit.h>

namespace Litho::Flora
{
Content build(const Settings& settings)
{
    auto content = Content {};
    addGrass(content.model, settings);
    addAccents(content.model, settings);
    addChimeTree(content, settings);

    auto& scene = content.model.scenes.emplace_back();
    scene.name = "flora";

    for (auto i = 0; i < content.model.nodes.size(); ++i)
        if (content.model.nodes[i].parent < 0)
            scene.roots.add(i);

    content.model.defaultScene = 0;
    content.model.bounds = EACPModels::sceneBounds(content.model);
    return content;
}
} // namespace Litho::Flora
