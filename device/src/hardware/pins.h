#pragma once

#include <array>

#include "hardware/channels.h"

// Raspberry Pi 5 wiring of the box's inputs and outputs
namespace pins {
    /// The 40-pin header's GPIO chip, RP1, and the label it reports
    constexpr const char* kChipPath = "/dev/gpiochip0";
    constexpr const char* kChipLabel = "pinctrl-rp1";

    struct Pin {
        /// BCM GPIO number, which is also the line's offset on RP1
        unsigned int gpio;
        /// True if the channel is active (pressed, or switched on) when the pin is low
        bool activeLow;
    };

    // Inputs use the Pi's internal pull-up, and an open input reads high.
    // Levers: high when pressed, low when released.
    // Nose poke: IR receiver output, low while the beam is unbroken and high during a poke.
    // Outputs: high is on.

    /// In the order of the `Input` enum
    constexpr std::array<Pin, kInputCount> kInputs = {{
        {24, false},  // Left lever
        {23, false},  // Right lever
        {17, false},  // Nose poke
    }};

    /// In the order of the `Output` enum
    constexpr std::array<Pin, kOutputCount> kOutputs = {{
        {22, false},  // Left lever light
        {26, false},  // Right lever light
        {27, false},  // Nose light
        {25, false},  // Water valve
    }};
}
