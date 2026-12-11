# Trials

A trial is one training or interval trial of a session. Training trials run the protocol's stage with `StageTrial`, and interval trials the inter-trial interval with `IntervalTrial`. Their behavior is described in [Sessions and Trials](../../../../docs/sessions-and-trials.md#stage-trial).

| File | Contents |
| --- | --- |
| `stage_trial.{h,cpp}` | `StageTrial`, a training trial of the protocol's stage, including the stimulus it shows |
| `interval_trial.{h,cpp}` | `IntervalTrial`, the inter-trial interval |

## How a Trial Runs

`SessionRunner` creates a new trial object for every trial. Member variables start fresh each trial. The sequence of calls is described in [Trial Cycle](../../../../docs/sessions-and-trials.md#trial-cycle).

`update()` runs once per display frame and returns without waiting or sleeping. `Timer` provides time-based checks, and an empty duration never expires. A trial is written as a state machine: an `enum class Phase` member, a `Timer`, and a `switch` in `update()`, as in `StageTrial`.

## Adding a Stage Setting

1. Add the field to the stage structs in [../protocol.h](../protocol.h) and read it in `parseProtocol()` in [../protocol.cpp](../protocol.cpp), with any checks it needs.

2. Use it in `StageTrial`, reading it from `context.stage()`, and test it in `device/tests/test_stage_trial.cpp`.

3. Add it to the dashboard's schema, types, presets, editor, and summary (see [Adding a Stage Setting](../../../../dashboard/README.md#adding-a-stage-setting)), and to [Stage](../../../../shared/README.md#stage).

## The Trial Context

`TrialContext` ([../trial_context.h](../trial_context.h)) is the only interface a trial needs. Its header documents every function and the recording rules. Main methods:

* Inputs: `pressedAt()`
* Outputs: `setOutput()`, `pulse()`, `pulsing()`
* Displays: `showGrating()`, `clearDisplays()`
* Task events: `enterState()`, `goCue()`, `respond()`, `recordStimulusSide()`, `setCorrectChoice()`, `deliverWater()`, `rewardLick()`, `rewardFeedback()`, `errorFeedback()`
* Stage and randomness: `stage()`, `coinFlip()`
* Completion: `complete()`

A change is accepted one [debounce](../../../../docs/device-architecture.md#input-debounce) period after its last edge. A press that began just before the go cue can be seen after it. Compare `pressedAt()` with the time `goCue()` returned to ignore such presses, as `leverPressSince()` in `stage_trial.cpp` does.

The stage's settings are listed in [shared/README.md](../../../../shared/README.md#stage) and defined in `Stage` in [../protocol.h](../protocol.h). `limit()` in [../timer.h](../timer.h) converts a limit setting, where 0 is unlimited, to a `Timer` duration.
