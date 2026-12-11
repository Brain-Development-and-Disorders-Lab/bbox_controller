#pragma once

#include "session/trial_context.h"

// A single trial, created fresh for every training or interval trial. `begin()` sets up the first state,
// `update()` is called every frame to check inputs and timers, and the trial calls `context.complete()` when it is
// done. Calling `context.enterState()` on each change of state, and the task event functions (`goCue()`, `respond()`,
// `deliverWater()`, `rewardFeedback()`, `errorFeedback()`) as they happen, fills in the trial's data.
// See `trials/stage_trial.cpp` for an example.
class Trial {
public:
    virtual ~Trial() = default;

    /// Sets up the first state, called once with fresh outputs and no gratings shown
    virtual void begin(TrialContext& context) = 0;
    /// Checks inputs and timers, called every frame until `context.complete()`
    virtual void update(TrialContext& context) = 0;
};
