#include "NodeHierarchy.h"

#include <algorithm>
#include <stdexcept>

namespace Litho::Render
{
using namespace EACPModels;

namespace
{
Mat4 matrixOf(const TRS& local)
{
    return Mat4::fromTRS(local.translation, local.rotation, local.scale);
}

bool isSame(const TRS& a, const TRS& b)
{
    return a.translation == b.translation && a.rotation == b.rotation
           && a.scale == b.scale;
}
} // namespace

NodeHierarchy::NodeHierarchy(const Vector<Node>& nodes)
{
    auto count = nodes.size();
    worlds.resize(count);
    isHeld.resize(count, 0);
    isDirty.resize(count, 0);
    movedIn.resize(count, updates);
    positions.resize(count, 0);
    subtreeEnds.resize(count, 0);
    order.reserve(count);

    for (const auto& node: nodes)
    {
        locals.add(node.local);
        localMatrices.add(matrixOf(node.local));
        parents.add(node.parent);
    }

    auto pending = Vector<int> {};

    for (int root = 0; root < count; ++root)
    {
        if (parents[root] != -1)
            continue;

        pending.add(root);

        while (!pending.empty())
        {
            auto node = pending.back();
            pending.pop_back();
            positions[node] = order.size();
            order.add(node);
            place(node);

            for (auto child: nodes[node].children)
                pending.add(child);
        }
    }

    if (order.size() != count)
        throw std::runtime_error("NodeHierarchy: the nodes form a cycle");

    for (int i = count - 1; i >= 0; --i)
    {
        auto node = order[i];
        subtreeEnds[node] = std::max(subtreeEnds[node], i + 1);

        if (auto parent = parents[node]; parent != -1)
            subtreeEnds[parent] = std::max(subtreeEnds[parent], subtreeEnds[node]);
    }
}

void NodeHierarchy::setLocal(int node, const TRS& local)
{
    if (isHeld[node] == 0 && isSame(locals[node], local))
        return;

    locals[node] = local;
    localMatrices[node] = matrixOf(local);
    isHeld[node] = 0;
    markDirty(node);
}

void NodeHierarchy::setWorld(int node, const Mat4& world)
{
    if (isHeld[node] != 0 && worlds[node] == world)
        return;

    worlds[node] = world;
    isHeld[node] = 1;
    markDirty(node);
}

int NodeHierarchy::update()
{
    ++updates;
    std::sort(dirtyPositions.begin(), dirtyPositions.end());
    auto done = 0;
    auto placed = 0;

    for (auto start: dirtyPositions)
    {
        isDirty[order[start]] = 0;

        // Inside a subtree already walked.
        if (start < done)
            continue;

        done = subtreeEnds[order[start]];
        placed += done - start;

        for (int i = start; i < done; ++i)
        {
            place(order[i]);
            movedIn[order[i]] = updates;
        }
    }

    dirtyPositions.clear();
    return placed;
}

void NodeHierarchy::markDirty(int node)
{
    if (isDirty[node] != 0)
        return;

    isDirty[node] = 1;
    dirtyPositions.add(positions[node]);
}

void NodeHierarchy::place(int node)
{
    if (isHeld[node] != 0)
        return;

    auto parent = parents[node];
    worlds[node] =
        parent == -1 ? localMatrices[node] : worlds[parent] * localMatrices[node];
}
} // namespace Litho::Render
