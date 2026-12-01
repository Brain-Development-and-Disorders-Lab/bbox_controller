// Pi build only, libgpiod is not available on macOS
#ifdef TARGET_PI

#include "hardware/pi_gpio.h"

#include <exception>
#include <string>

#include <spdlog/spdlog.h>

#include "hardware/pins.h"

PiGpio::~PiGpio() {
    // Released pins keep their last value, outputs are switched off first
    resetOutputs();
}

bool PiGpio::open() {
    try {
        gpiod::chip chip(pins::kChipPath);
        const std::string label = chip.get_info().label();
        if (label != pins::kChipLabel) {
            spdlog::error("[GPIO] {} is \"{}\", not \"{}\", is this a Raspberry Pi 5?", pins::kChipPath, label,
                          pins::kChipLabel);
            return false;
        }

        auto builder = chip.prepare_request();
        builder.set_consumer("behavior_box_device");
        for (const auto& pin : pins::kInputs) {
            builder.add_line_settings(pin.gpio, gpiod::line_settings()
                                                    .set_direction(gpiod::line::direction::INPUT)
                                                    .set_bias(gpiod::line::bias::PULL_UP)
                                                    .set_active_low(pin.activeLow));
            inputOffsets_.push_back(pin.gpio);
        }
        for (const auto& pin : pins::kOutputs) {
            builder.add_line_settings(pin.gpio, gpiod::line_settings()
                                                    .set_direction(gpiod::line::direction::OUTPUT)
                                                    .set_active_low(pin.activeLow)
                                                    .set_output_value(gpiod::line::value::INACTIVE));
        }
        request_ = builder.do_request();
    } catch (const std::exception& error) {
        // Common causes: the user is not in the `gpio` group, or a pin is claimed by another process
        spdlog::error("[GPIO] Unable to claim the GPIO pins: {}", error.what());
        return false;
    }

    spdlog::info("[GPIO] Claimed pins on {}", pins::kChipPath);
    poll();
    return true;
}

void PiGpio::poll() {
    if (!request_) {
        return;
    }

    try {
        const auto values = request_->get_values(inputOffsets_);
        for (size_t i = 0; i < kInputCount; i++) {
            inputs_[i] = values[i] == gpiod::line::value::ACTIVE;
        }
        readFailing_ = false;
    } catch (const std::exception& error) {
        // Inputs keep their last value
        if (!readFailing_) {
            spdlog::error("[GPIO] Unable to read inputs: {}", error.what());
            readFailing_ = true;
        }
    }
}

void PiGpio::write(Output output, bool on) {
    if (!request_) {
        return;
    }

    const size_t i = static_cast<size_t>(output);
    try {
        request_->set_value(pins::kOutputs[i].gpio, on ? gpiod::line::value::ACTIVE : gpiod::line::value::INACTIVE);
        outputs_[i] = on;
    } catch (const std::exception& error) {
        spdlog::error("[GPIO] Unable to switch {} {}: {}", kOutputNames[i], on ? "on" : "off", error.what());
    }
}

#endif
