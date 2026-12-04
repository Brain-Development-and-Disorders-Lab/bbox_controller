#pragma once

#include "hardware/gpio.h"

// In-memory GPIO used when simulating, inputs change through `simulate()` instead of sensors. Simulated inputs are
// debounced like the hardware's, so a key must be held for the input's debounce period.
class MockGpio final : public Gpio {
public:
    ~MockGpio() override { stopPulses(); }

    /// Sets an input as if its sensor had changed now, e.g. from a simulator key
    void simulate(Input input, bool active) { inputEdge(input, active, Clock::now()); }

protected:
    bool setOutput(Output, bool) override { return true; }
};
