#pragma once

#include <chrono>

// The device's clock for every recorded time. On Linux `steady_clock` is CLOCK_MONOTONIC, the clock of the kernel's GPIO
// edge timestamps. Kernel and device times are directly comparable.
using Clock = std::chrono::steady_clock;
using Milliseconds = std::chrono::milliseconds;
