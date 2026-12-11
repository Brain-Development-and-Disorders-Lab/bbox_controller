#include "support/manual_time.h"

#include <atomic>

namespace {
    // Atomic: `Gpio`'s pulse thread reads the clock
    std::atomic<bool> stopped{false};
    std::atomic<Clock::rep> stoppedAt{0};
}

Clock::time_point Clock::now() {
    if (stopped) {
        return time_point(duration(stoppedAt.load()));
    }
    return std::chrono::steady_clock::now();
}

ManualTime::ManualTime() {
    stoppedAt = std::chrono::steady_clock::now().time_since_epoch().count();
    stopped = true;
}

ManualTime::~ManualTime() {
    stopped = false;
}

void ManualTime::advance(Clock::duration duration) {
    stoppedAt += duration.count();
}
