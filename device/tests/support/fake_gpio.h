#pragma once

#include <array>
#include <atomic>
#include <chrono>
#include <thread>
#include <vector>

#include <doctest/doctest.h>

#include "hardware/gpio_backend.h"

// The fake box's input edges and output pins, owned by the test and used through `FakeGpioBackend`
struct FakeHardware {
    /// An input edge timed now, read by the next `Gpio::poll()`
    void edge(Input input, bool active) { edges.push_back({input, active, Clock::now()}); }

    std::vector<InputChange> edges;
    // The last successful switch-on of each output. Written by `Gpio` on the main thread.
    std::array<Clock::time_point, kOutputCount> switchedOnAt{};
    // The number of switch-offs to fail, counted down by each failure. Atomic: the pulse thread switches outputs off.
    std::atomic<int> switchOffFailures{0};
};

// A `GpioBackend` on `FakeHardware`. Every input starts inactive.
class FakeGpioBackend final : public GpioBackend {
public:
    explicit FakeGpioBackend(FakeHardware& hardware) : hardware_(hardware) {}

    bool open(std::array<bool, kInputCount>& levels) override {
        levels.fill(false);
        return true;
    }

    void readEdges(std::vector<InputChange>& edges) override {
        edges.insert(edges.end(), hardware_.edges.begin(), hardware_.edges.end());
        hardware_.edges.clear();
    }

    bool setOutput(Output output, bool on) override {
        if (!on && hardware_.switchOffFailures > 0) {
            hardware_.switchOffFailures--;
            return false;
        }
        if (on) {
            hardware_.switchedOnAt[static_cast<size_t>(output)] = Clock::now();
        }
        return true;
    }

private:
    FakeHardware& hardware_;
};

/// Waits for a condition set by `Gpio`'s pulse thread. Fails the test if it is not met within 5 s of real time.
template <class Condition>
void waitUntil(Condition condition) {
    const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (!condition()) {
        if (std::chrono::steady_clock::now() >= limit) {
            FAIL("the pulse thread did not respond");
        }
        std::this_thread::yield();
    }
}
