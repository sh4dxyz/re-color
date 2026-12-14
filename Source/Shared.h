#pragma once
#include <algorithm>
#include <cmath>

namespace recolor
{
// LFO rate in synced mode = (bars per second) * multiplier. Table read from Rebound 2's calcLfoTimes (12 outputs).
inline constexpr double kSyncMult[12] = { 0.0, 1.0 / 32, 1.0 / 16, 1.0 / 8, 1.0 / 4, 1.0 / 2, 1.0, 2.0, 4.0, 8.0, 16.0, 32.0 };
inline const char* const kSyncLabels[12] = { "Still", "32/1", "16/1", "8/1", "4/1", "2/1", "1/1", "1/2", "1/4", "1/8", "1/16", "1/32" };

// speed parameter is 0.99 .. 12 ; the original picks output int(speed + 1) of 12
inline int syncIndex (float speed) { return std::clamp ((int) std::floor (speed), 0, 11); }

// free-running rate in Hz (original: scale 0.99 12 0 9 exp 0.2)
inline double freeRateHz (float speed)
{
    const double n = std::clamp ((speed - 0.99) / (12.0 - 0.99), 0.0, 1.0);
    return 9.0 * std::pow (n, 0.2);
}
}
