#pragma once

#include <array>
#include <cstddef>

#include "timing.h"

// Digital inputs read from the behavior box
enum class Input { LeftLever, RightLever, NosePoke };
constexpr size_t kInputCount = 3;

// Digital outputs driven by the device
enum class Output { LeftLeverLight, RightLeverLight, NoseLight, WaterValve };
constexpr size_t kOutputCount = 4;

// Names used in messages to the dashboard, matching `InputChannel` in `dashboard/types/index.d.ts`
constexpr std::array<const char*, kInputCount> kInputNames = {"left_lever", "right_lever", "nose_poke"};
constexpr std::array<const char*, kOutputCount> kOutputNames = {
    "left_lever_light", "right_lever_light", "nose_light", "water_valve"};

/// Debounce period of every input. An input changes once it has held a new level for this long. Shorter presses and
/// beam breaks are ignored.
constexpr Milliseconds kInputDebounce{10};

/// Longest output pulse accepted from the dashboard, as a hardware test duration or a protocol's `water_reward_ms`
constexpr Milliseconds kMaxPulse{10000};

// An input changing level: a raw edge from a `GpioBackend`, or a debounced change from `Gpio` timed at its first edge
struct InputChange {
    Input input;
    bool active;  // The input's level after the change
    Clock::time_point time;
};

// An output switched on or off, timed when the hardware was set
struct OutputChange {
    Output output;
    bool on;
    Clock::time_point time;
};
