#pragma once

#include <array>
#include <optional>

#include <gpiod.hpp>

#include "hardware/gpio.h"

// Raspberry Pi 5 GPIO backend, using libgpiod v2 and the kernel's GPIO character device.
//
// Inputs request edge events on both edges. The kernel timestamps each edge in its interrupt handler with
// CLOCK_MONOTONIC, the same clock as `Clock`, and the device debounces them itself. The kernel's own debounce is not
// used: the Pi 5's GPIO chip has none in hardware, and the kernel's software debounce timestamps an edge when its
// debounce timer expires, not when the edge happened.
class PiGpio final : public Gpio {
public:
    PiGpio();
    ~PiGpio() override;

    /// Claims every pin in `pins.h` and reads the inputs' starting levels
    bool open() override;

protected:
    bool setOutput(Output output, bool on) override;
    void readEdges() override;

private:
    std::optional<gpiod::line_request> request_;  // Empty until `open()` succeeds
    gpiod::edge_event_buffer events_;
    // The kernel numbers each line's events, a gap means its event buffer overflowed and edges were lost
    std::array<std::optional<unsigned long>, kInputCount> lastSeqno_{};
    // Set after a failed read, suppresses repeat log messages
    bool readFailing_ = false;
    std::array<bool, kOutputCount> writeFailing_{};  // Guarded by `mutex_`
};
