#pragma once

#include <optional>

#include "session/timer.h"
#include "session/trial_context.h"

// A reward at the water port: the port light turns on and water is delivered, then the light turns off at the first
// lick or when the time limit passes
class RewardRetrieval {
public:
    /// Turns the port light on, delivers water, and starts waiting for a lick
    /// @param limit Time allowed to lick, no limit if empty
    void start(TrialContext& context, std::optional<Milliseconds> limit);

    enum class Result { Waiting, Licked, Expired };

    /// Checks for a lick or the time limit, call every frame after `start()`
    /// @return `Licked` or `Expired` in the frame the port light turns off, otherwise `Waiting`
    Result update(TrialContext& context);

    /// True once the port light is off and the water valve has closed
    bool done(const TrialContext& context) const;

private:
    bool waiting_ = false;
    Clock::time_point startedAt_;
    Timer timer_;
};
