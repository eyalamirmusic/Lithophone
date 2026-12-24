#pragma once

#include "NodeHierarchy.h"

#include <EACPModelsRender/Deformation.h>
#include <EACPModelsRender/GpuModel.h>

#include <optional>
#include <string_view>

namespace Litho::Render
{
using eacp::Maths::Mat4;
using eacp::Maths::TRS;
using eacp::Maths::Vec2;
using eacp::Maths::Vec3;

struct NodeHandle
{
    bool isValid() const { return index >= 0; }

    int index = -1;
};

struct MaterialHandle
{
    bool isValid() const { return index >= 0; }

    int index = -1;
};

// The one model the renderer draws, put together from the content modules'
// parts, and everything about it that changes from frame to frame. Setters
// ignore invalid handles and cost nothing where the value stays the same.
//
// It stays where it is, as the renderer knows its model by address.
class Scene
{
public:
    Scene() = default;
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    // See mergeInto for what it refuses. Not after prepare().
    void add(EACPModels::Model part);

    // Ends the build phase on the CPU alone; upload() does it too.
    void prepare();

    // Also hands every material named *.sway to the renderer's wind. False
    // without a GPU.
    bool upload();

    NodeHandle node(std::string_view name) const;
    MaterialHandle material(std::string_view name) const;

    // By number where the rest of the name is one: rock.2 before rock.10.
    eacp::Vector<NodeHandle> nodesWithPrefix(std::string_view prefix) const;

    void setLocal(NodeHandle node, const TRS& local);

    // Takes the node out of its parent's hands until the next setLocal; its
    // children follow it.
    void setWorld(NodeHandle node, const Mat4& world);

    // reflectedScale brightens it in ray-traced reflections, which know an
    // emissive texture by its average alone.
    void setEmissive(MaterialHandle material,
                     const Vec3& radiance,
                     float reflectedScale = 1.f);

    // The lights that change, in place of the last ones. The first point light
    // that casts shadows takes the one shadowed point slot, the first four
    // such spots the spot slots.
    void setLights(eacp::Span<const EACPModels::PunctualLight> lights);

    // The directional light all others come after: GameRenderer sets it.
    void setKeyLight(const EACPModels::PunctualLight& light);

    // Brings world matrices, skin palettes and lights up to date, and returns
    // how many matrices that took. GameRenderer::render() calls it.
    int commit();

    // As placed by the last commit.
    TRS local(NodeHandle node) const;
    Mat4 world(NodeHandle node) const;

    const EACPModels::Model& model() const { return merged; }
    const EACPModels::Render::GpuModel& gpuModel() const { return uploaded; }

    // Points into this scene, up to date after commit().
    const EACPModels::Render::ModelDeformation& deformation() const { return posed; }

private:
    struct SkinnedNode
    {
        int node = -1;
        int skin = -1;
        eacp::Vector<Mat4> palette;
    };

    bool contains(NodeHandle node) const;
    bool hasMoved(const SkinnedNode& skinned) const;
    void refreshPalette(SkinnedNode& skinned) const;
    void commitLights();

    EACPModels::Model merged;
    EACPModels::Render::GpuModel uploaded;
    EACPModels::Render::ModelDeformation posed;
    NodeHierarchy hierarchy;
    eacp::Vector<SkinnedNode> skinnedNodes;

    std::optional<EACPModels::PunctualLight> keyLight;
    eacp::Vector<EACPModels::PunctualLight> changingLights;
    eacp::Vector<EACPModels::PunctualLight> modelLights;
    bool lightsChanged = true;
    bool isPrepared = false;
};
} // namespace Litho::Render
