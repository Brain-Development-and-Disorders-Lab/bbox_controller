#pragma once

#include "timing.h"

// Stops `Clock` for the lifetime of this object. Time then moves only through `advance()`. Without one, `Clock::now()`
// is the real time. One at a time.
//
// The test build links `manual_time.cpp`, which defines `Clock::now()`, in place of `src/timing.cpp`.
class ManualTime {
public:
    /// Stops the clock at the current real time
    ManualTime();
    /// Restarts the real clock
    ~ManualTime();

    ManualTime(const ManualTime&) = delete;
    ManualTime& operator=(const ManualTime&) = delete;

    void advance(Clock::duration duration);
};
