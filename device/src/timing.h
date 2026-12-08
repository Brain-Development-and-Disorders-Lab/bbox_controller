#pragma once

#include <chrono>

// The device's clock for every recorded time. On Linux `steady_clock` is CLOCK_MONOTONIC, the clock the kernel uses for
// GPIO edge timestamps, so kernel and device times can be compared directly.
using Clock = std::chrono::steady_clock;
using Milliseconds = std::chrono::milliseconds;
