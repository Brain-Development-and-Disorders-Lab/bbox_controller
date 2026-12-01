#pragma once

#include <array>
#include <optional>

#include <gpiod.hpp>

#include "hardware/gpio.h"

// Raspberry Pi 5 GPIO backend, using libgpiod v2 and the kernel's GPIO character device
class PiGpio final : public Gpio {
public:
    ~PiGpio() override;

    /// Claims every pin in `pins.h`
    bool open() override;
    void poll() override;

    /// The input's value from the last `poll()`
    bool read(Input input) const override { return inputs_[static_cast<size_t>(input)]; }
    bool state(Output output) const override { return outputs_[static_cast<size_t>(output)]; }
    void write(Output output, bool on) override;

private:
    std::optional<gpiod::line_request> request_;  // Empty until `open()` succeeds
    gpiod::line::offsets inputOffsets_;
    std::array<bool, kInputCount> inputs_{};
    std::array<bool, kOutputCount> outputs_{};
    bool readFailing_ = false;  // Set after a failed read, suppresses repeat log messages
};
