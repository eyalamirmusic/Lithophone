#include "Analysis.h"

#include <NanoTest/NanoTest.h>

#include <atomic>
#include <cstdlib>
#include <new>

using namespace nano;
using namespace Litho::Audio;
using namespace Litho::Audio::Testing;

namespace
{
std::atomic<int> numAllocations {0};

void* allocate(std::size_t size)
{
    ++numAllocations;

    if (auto* memory = std::malloc(size > 0 ? size : 1))
        return memory;

    throw std::bad_alloc {};
}
} // namespace

void* operator new(std::size_t size)
{
    return allocate(size);
}

void* operator new[](std::size_t size)
{
    return allocate(size);
}

void operator delete(void* memory) noexcept
{
    std::free(memory);
}

void operator delete[](void* memory) noexcept
{
    std::free(memory);
}

void operator delete(void* memory, std::size_t) noexcept
{
    std::free(memory);
}

void operator delete[](void* memory, std::size_t) noexcept
{
    std::free(memory);
}

namespace
{
auto tAllocations = test("Audio/events and rendering never allocate") = []
{
    auto stage = Stage {};
    auto left = std::vector<float>(4096);
    auto right = std::vector<float>(4096);
    auto& engine = stage.engine;
    auto before = numAllocations.load();

    // Enough at once to steal voices.
    for (auto round = 0; round < 8; ++round)
    {
        for (auto i = 0; i < numStones; ++i)
        {
            engine.strikeStone(i, 1.f, {0.f, 1.f, 14.f});
            engine.singStone(i, 1.f, {0.f, 1.f, 14.f});
        }

        for (auto i = 0; i < 4; ++i)
        {
            engine.impact(static_cast<Body>(i), 0.5f, 1.f, {});
            engine.footstep(static_cast<Surface>(i), 1.f, {});
            engine.land(static_cast<Surface>(i), 1.f, {});
            engine.cue(static_cast<Cue>(i));
        }

        engine.heartNote(1.f);
        engine.jump({});
        engine.whoosh(1.f, {});
        engine.splash(1.f, {});
        engine.wade(1.f, {});
        engine.setListener({});
        engine.renderOffline(left.data(), right.data(), 4096);
        engine.hush();
        engine.levels();
    }

    check(numAllocations.load() == before);
};
} // namespace
