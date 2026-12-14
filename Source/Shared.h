#pragma once
#include <algorithm>
#include <cmath>

namespace recolor
{
// beats (quarter notes) per LFO cycle in synced mode, slowest -> fastest (approximation, see docs/DSP_SPEC.md)
inline constexpr double kSyncBeats[10] = { 32, 16, 8, 4, 2, 1, 0.5, 0.25, 0.125, 0.0625 };
inline const char* const kSyncLabels[10] = { "8", "4", "2", "1", "1/2", "1/4", "1/8", "1/16", "1/32", "1/64" };

inline int syncIndex (float speed)
{
    const double t = std::clamp ((speed - 0.99) / (12.0 - 0.99), 0.0, 1.0);
    return std::clamp ((int) std::floor (std::pow (t, 0.2) * 9.999), 0, 9);
}
}
