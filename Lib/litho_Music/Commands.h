#pragma once

#include <array>
#include <atomic>
#include <cstdint>

namespace Litho::Music
{
struct Command
{
    enum class Type
    {
        Layers,
        Struck,
        Round,
        Finale,
        Wrong,
        Reset
    };

    Type type = Type::Wrong;
    int value = 0;
};

// Single producer, single consumer. Half the space is kept for the commands that
// change the score's state, so a flood of strikes cannot push one out.
class CommandQueue
{
public:
    void push(Command command) noexcept
    {
        auto written = writeCount.load(std::memory_order_relaxed);
        auto waiting = written - readCount.load(std::memory_order_acquire);
        auto decorative = command.type == Command::Type::Struck
                          || command.type == Command::Type::Wrong;

        if (waiting >= (decorative ? capacity / 2 : capacity))
            return;

        slots[written % capacity] = command;
        writeCount.store(written + 1, std::memory_order_release);
    }

    bool pop(Command& command) noexcept
    {
        auto read = readCount.load(std::memory_order_relaxed);

        if (read == writeCount.load(std::memory_order_acquire))
            return false;

        command = slots[read % capacity];
        readCount.store(read + 1, std::memory_order_release);
        return true;
    }

private:
    static constexpr auto capacity = std::uint32_t {256};

    std::array<Command, capacity> slots {};
    std::atomic<std::uint32_t> writeCount {0};
    std::atomic<std::uint32_t> readCount {0};
};
} // namespace Litho::Music
