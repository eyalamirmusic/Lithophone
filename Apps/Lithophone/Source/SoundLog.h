#pragma once

#include <litho_Core/Maths.h>

#include <string>
#include <string_view>

namespace Litho
{
// What was asked for beside a recording: a text file with one sound to a line, as
// "seconds kind detail amount distance", for tools that measure the recording.
class SoundLog
{
public:
    explicit SoundLog(bool isWanted)
        : wanted(isWanted)
    {
    }

    void advance(float dt) { seconds += (double) dt; }

    // The distance is the listener's, in metres.
    void add(std::string_view kind,
             std::string_view detail,
             float amount,
             float distance = 0.f);

    // Below 1 the limiter is at work.
    void limited(float gain);

    bool write(const std::string& path) const;

private:
    bool wanted = false;
    double seconds = 0.0;
    std::string lines;
};
} // namespace Litho
