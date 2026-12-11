#pragma once

#include <chrono>
#include <cstdint>
#include <optional>

namespace Executor
{
/* Recognizes a program spinning on TickCount: polling it again and again,
 * moments apart, while the tick it returns stays the same. Games of the
 * 1980s time themselves this way. Recognized, the wait can sleep until the
 * next tick instead of keeping the host's CPU busy; a program that does
 * real work between polls is never put to sleep. */
class TickSpinDetector
{
public:
    /* Polls of one tick, each within `closePoll` of the last, that make a
       spin. */
    static constexpr int spinPolls = 16;
    static constexpr std::chrono::microseconds closePoll{ 200 };

    /* One TickCount poll that returned `ticks` at host time `now`. True when
       the caller should sleep until the next tick. */
    bool poll(uint32_t ticks, std::chrono::microseconds now)
    {
        if(last && ticks == lastTicks && now - *last <= closePoll)
            repeats++;
        else
            repeats = 0;
        last = now;
        lastTicks = ticks;
        if(repeats < spinPolls)
            return false;
        repeats = 0;
        return true;
    }

private:
    std::optional<std::chrono::microseconds> last;
    uint32_t lastTicks = 0;
    int repeats = 0;
};
}
