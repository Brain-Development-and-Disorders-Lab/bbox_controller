#pragma once

#include <optional>

#include "timing.h"

// Countdown checked from the main loop, e.g. `timer.start(Milliseconds(500))` then `if (timer.expired())`
class Timer {
public:
    /// Restarts the countdown from the current time. An empty duration never expires.
    void start(std::optional<Milliseconds> duration) {
        deadline_ = duration ? std::optional<Clock::time_point>(Clock::now() + *duration) : std::nullopt;
    }

    /// True once the duration has passed, false before the first `start()`
    bool expired() const { return deadline_ && Clock::now() >= *deadline_; }

private:
    std::optional<Clock::time_point> deadline_;
};

/// A protocol time limit in milliseconds as a `Timer` duration, empty for unlimited (0)
inline std::optional<Milliseconds> limit(int ms) {
    return ms > 0 ? std::optional<Milliseconds>(ms) : std::nullopt;
}
