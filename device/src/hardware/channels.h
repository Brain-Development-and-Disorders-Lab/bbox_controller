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

/// Debounce period of each input, in the order of the `Input` enum. An input must hold a new level for this long to
/// change, so shorter presses or beam breaks are ignored. Zero disables debouncing for that input.
constexpr std::array<Milliseconds, kInputCount> kInputDebounce = {
    Milliseconds(10),  // Left lever
    Milliseconds(10),  // Right lever
    Milliseconds(10),  // Nose poke
};

/// Longest output pulse accepted from the dashboard, as a hardware test duration or a protocol's `valve_open_ms`
constexpr Milliseconds kMaxPulse{10000};

// A raw input edge from a `GpioBackend`, before debouncing
struct InputEdge {
    Input input;
    bool active;  // The input's level after the edge
    Clock::time_point time;
};

// A debounced input change, timed at its first edge
struct InputChange {
    Input input;
    bool active;
    Clock::time_point time;
};

// An output switched on or off, timed when the hardware was set
struct OutputChange {
    Output output;
    bool on;
    Clock::time_point time;
};
