#pragma once

#include "Voice.h"

namespace Litho::Audio
{
// The recipes. Each call draws fresh random variation, so no two are the same.
namespace Sounds
{
// Several voices make one sound. Fixed-size: built on the audio thread.
class Group
{
public:
    static constexpr auto capacity = 24;

    void add(const VoiceSpec& spec) noexcept
    {
        if (count < capacity)
            voices[static_cast<std::size_t>(count++)] = spec;
    }

    void clear() noexcept { count = 0; }
    const VoiceSpec* begin() const noexcept { return voices.data(); }
    const VoiceSpec* end() const noexcept { return voices.data() + count; }

private:
    std::array<VoiceSpec, capacity> voices;
    int count = 0;
};

VoiceSpec stoneContact(float velocity, float size, Random& random) noexcept;
VoiceSpec rock(float size, float impulse, Random& random) noexcept;
VoiceSpec chime(float size, float impulse, float rootHertz, Random& random) noexcept;
VoiceSpec mallet(float size, float impulse, Random& random) noexcept;
VoiceSpec pip(float size, float impulse, Random& random) noexcept;

VoiceSpec footstep(Surface surface, float intensity, Random& random) noexcept;
VoiceSpec jump(Random& random) noexcept;
void land(Surface surface, float intensity, Random& random, Group& group) noexcept;
VoiceSpec whoosh(float intensity, Random& random) noexcept;
void splash(float intensity, Random& random, Group& group) noexcept;

// `rootHertz` is the D the whole game is tuned to (D4).
void cue(Cue cue, float rootHertz, Random& random, Group& group) noexcept;
} // namespace Sounds
} // namespace Litho::Audio
