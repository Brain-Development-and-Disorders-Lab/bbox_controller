#pragma once

#include "hardware/gpio_backend.h"

// Backend for simulated builds: inputs change through `simulate()`, e.g. from simulator keys, and outputs only exist
// as `Gpio`'s state. Simulated inputs are debounced like the hardware's. A key registers once held for the
// input's debounce period.
class SimulatedGpioBackend final : public GpioBackend {
public:
    /// Sets an input as if its sensor changed at the current time. Main thread only, like `Gpio::poll()`.
    void simulate(Input input, bool active) { edges_.push_back({input, active, Clock::now()}); }

    bool open(std::array<bool, kInputCount>& levels) override {
        levels.fill(false);
        return true;
    }

    void readEdges(std::vector<InputChange>& edges) override {
        edges.insert(edges.end(), edges_.begin(), edges_.end());
        edges_.clear();
    }

    bool setOutput(Output, bool) override { return true; }

private:
    std::vector<InputChange> edges_;  // Simulated since the last `readEdges()`
};
