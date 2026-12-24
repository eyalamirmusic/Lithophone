#pragma once

#include <EACPModels/Model/Node.h>

#include <cstdint>

namespace Litho::Render
{
// The world matrices of a model's nodes while some of them move. Nodes are kept
// parents first with every subtree in one run, so an update walks only the runs
// under what changed.
class NodeHierarchy
{
public:
    NodeHierarchy() = default;

    // Throws std::runtime_error on a cycle.
    explicit NodeHierarchy(const eacp::Vector<EACPModels::Node>& nodes);

    // Places the node by its parent again after a setWorld.
    void setLocal(int node, const eacp::Maths::TRS& local);

    // Holds the node there whatever its parent does; its children follow it.
    void setWorld(int node, const eacp::Maths::Mat4& world);

    // Returns how many world matrices it recomputed.
    int update();

    // Whether the last update recomputed the node.
    bool hasMoved(int node) const { return movedIn[node] == updates; }

    const eacp::Maths::TRS& getLocal(int node) const { return locals[node]; }
    const eacp::Maths::Mat4& getWorld(int node) const { return worlds[node]; }
    const eacp::Vector<eacp::Maths::Mat4>& getWorlds() const { return worlds; }
    int size() const { return worlds.size(); }

private:
    void markDirty(int node);
    void place(int node);

    eacp::Vector<eacp::Maths::TRS> locals;
    eacp::Vector<eacp::Maths::Mat4> localMatrices;
    eacp::Vector<eacp::Maths::Mat4> worlds;
    eacp::Vector<int> parents;
    eacp::Vector<std::uint8_t> isHeld;

    // The walk order, each node's place in it, and one past its subtree's end.
    eacp::Vector<int> order;
    eacp::Vector<int> positions;
    eacp::Vector<int> subtreeEnds;

    eacp::Vector<int> dirtyPositions;
    eacp::Vector<std::uint8_t> isDirty;
    eacp::Vector<std::uint32_t> movedIn;
    std::uint32_t updates = 1;
};
} // namespace Litho::Render
