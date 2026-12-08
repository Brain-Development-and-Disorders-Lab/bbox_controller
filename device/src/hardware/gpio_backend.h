#pragma once

#include <array>
#include <vector>

#include "hardware/channels.h"

// The platform-specific part of `Gpio`: claiming the hardware, reading input edges, and setting output pins.
// Debouncing, pulses, and the output log are handled by `Gpio`, the same on every platform.
//
// `Gpio` calls every method with its lock held, from the main thread or its pulse thread, so a backend needs no
// locking of its own.
class GpioBackend {
public:
    virtual ~GpioBackend() = default;

    /// Claims the hardware, called once before the main loop starts
    /// @param levels Set to each input's level when claimed, in the order of the `Input` enum
    /// @return False if the hardware can't be used, the reason is logged
    virtual bool open(std::array<bool, kInputCount>& levels) = 0;
    /// Appends the input edges since the last call, in time order
    virtual void readEdges(std::vector<InputChange>& edges) = 0;
    /// Sets an output's pin
    /// @return False if the pin couldn't be set, the reason is logged
    virtual bool setOutput(Output output, bool on) = 0;
    /// How long an edge can be timestamped before `readEdges()` returns it. `Gpio` settles changes this long before
    /// each poll so such an edge is not missed.
    virtual Clock::duration edgeLatency() const { return {}; }
};
