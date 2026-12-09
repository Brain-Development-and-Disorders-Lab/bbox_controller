#pragma once

#include <optional>

#include "session/trial_context.h"

// A lever press and the choice it makes
struct LeverPress {
    Choice choice;
    Clock::time_point time;  // When the press began
};

/// The lever press accepted this frame that began at or after `since`, the earlier one if both levers were pressed.
/// Excludes a press that began before `since` and was accepted after it.
std::optional<LeverPress> leverPressSince(const TrialContext& context, Clock::time_point since);
