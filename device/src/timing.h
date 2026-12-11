#pragma once

#include <chrono>

// The device's clock for every recorded time, `steady_clock` underneath. On Linux that is CLOCK_MONOTONIC, the clock of
// the kernel's GPIO edge timestamps, so kernel and device times are directly comparable.
//
// `now()` is defined in `timing.cpp`. The unit tests link `tests/support/manual_time.cpp` in its place, which lets a test
// stop and advance time.
struct Clock {
    using duration = std::chrono::steady_clock::duration;
    using rep = duration::rep;
    using period = duration::period;
    using time_point = std::chrono::steady_clock::time_point;
    static constexpr bool is_steady = true;

    static time_point now();
};

using Milliseconds = std::chrono::milliseconds;
