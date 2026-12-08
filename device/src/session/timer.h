#pragma once

#include "timing.h"

// Countdown checked from the main loop, e.g. `timer.start(Milliseconds(500))` then `if (timer.expired())`
class Timer {
public:
    /// Restarts the countdown from now
    void start(Milliseconds duration) { deadline_ = Clock::now() + duration; }

    /// True once the duration has passed, and before the first `start()`
    bool expired() const { return Clock::now() >= deadline_; }

private:
    Clock::time_point deadline_ = Clock::now();
};
