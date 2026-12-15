// pace-rate-1212 (user decision: option 2): the esrgan texture network's GPU budget per present, from the real present period.
// pace = clamp(period - 12.5 ms, 1, 4): 4 ms up to ~60.6 Hz (a 16.7 ms frame has the room), 1 ms from 74 Hz up
// (120 / 144 / 240 / no limit keep the 1 ms that pace144-1212 measured as free on a GTX 1650). The period is the median of
// the last real present intervals (the presenter's at 60, the show thread's above 60), so a "no limit" rate or a monitor
// that runs off its nominal rate gets its measured period; fewer than 8 intervals, or none valid: the 1 ms floor.
// A game that runs slow at 60 (longer intervals) keeps 4 ms; its late presents still hold the network (TexPace's late rule).
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace toa::render
{
    constexpr double kTexPaceRateMin = 1.0, kTexPaceRateMax = 4.0, kTexPaceRateRoom = 12.5;

    inline double texPaceRateMs(double medianIntervalMs, size_t samples)
    {
        if (samples < 8u || !std::isfinite(medianIntervalMs) || !(medianIntervalMs > 0.0))
            return kTexPaceRateMin;
        return std::clamp(medianIntervalMs - kTexPaceRateRoom, kTexPaceRateMin, kTexPaceRateMax);
    }
}
