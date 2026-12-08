#pragma once

#include <memory>

#include "session/protocol.h"
#include "session/trial_context.h"

// A single trial, created fresh for every repetition of a timeline item. Trials are typically a small state machine:
// `begin()` sets up the first state, `update()` is called every frame to check inputs and timers, and the trial calls
// `context.complete()` when it is done. Calling `context.enterState()` on each change of state, and the task event
// functions (`goCue()`, `respond()`, `deliverWater()`, `errorFeedback()`) as they happen, fills in the trial's data.
// See `trials/stage_01_trial.cpp` for an example.
class Trial {
public:
    virtual ~Trial() = default;

    /// Sets up the first state, called once with fresh outputs and blank displays
    virtual void begin(TrialContext& context) = 0;
    /// Checks inputs and timers, called every frame until `context.complete()`
    virtual void update(TrialContext& context) = 0;
};

/// True if the device has a trial for the timeline item's type and stage. New stages are added in `kStages` in
/// `trial.cpp`.
bool isImplemented(const TimelineItem& item);

/// A new trial for a timeline item
/// @return Null if `isImplemented()` is false for the item
std::unique_ptr<Trial> createTrial(const TimelineItem& item);
