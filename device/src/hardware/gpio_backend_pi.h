#pragma once

#include <array>
#include <optional>

#include <gpiod.hpp>

#include "hardware/gpio_backend.h"

// Raspberry Pi 5 backend, using libgpiod v2 and the kernel's GPIO character device. Pi build only.
//
// Inputs request edge events on both edges. The kernel timestamps each edge in its interrupt handler with
// CLOCK_MONOTONIC, the same clock as `Clock`, and `Gpio` debounces them. The kernel's debounce is not used. The
// Pi 5's GPIO chip has no hardware debounce, and the kernel's software debounce timestamps an edge when its debounce
// timer expires.
class PiGpioBackend final : public GpioBackend {
public:
    PiGpioBackend();

    /// Claims every pin in `pins.h`
    bool open(std::array<bool, kInputCount>& levels) override;
    void readEdges(std::vector<InputChange>& edges) override;
    bool setOutput(Output output, bool on) override;
    Clock::duration edgeLatency() const override;

private:
    std::optional<gpiod::line_request> request_;  // Empty until `open()` succeeds
    gpiod::edge_event_buffer events_;
    // The kernel numbers each line's events. A gap means its event buffer overflowed and edges were lost.
    std::array<std::optional<unsigned long>, kInputCount> lastSeqno_{};
    // Set after a failure until the next success. Suppresses repeat log messages.
    bool readFailing_ = false;
    std::array<bool, kOutputCount> writeFailing_{};
};
