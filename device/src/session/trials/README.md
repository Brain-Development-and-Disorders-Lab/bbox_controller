# Trials

A trial is one run of a timeline item in a protocol. This folder holds the trial implementations. Each training stage is a class here, as is the interval.

The implemented trials and their behavior are listed in [Sessions and Trials](../../../../docs/sessions-and-trials.md#implemented-trials).

| File | Contents |
| --- | --- |
| `interval_trial.{h,cpp}` | `IntervalTrial`, the `interval` timeline item |
| `stage_0X_trial.{h,cpp}` | `Stage0XTrial`, training stage X, for stages 1 to 4 |
| `utils/cue.{h,cpp}` | `Cue`, the grating shown at onset, recorded as `cueSide` and `cueHemisphere`, and the lever it rewards |
| `utils/reward_retrieval.{h,cpp}` | `RewardRetrieval`, the port light and water delivery that end at a lick, recorded as `rewardLick_times` |
| `utils/lever_press.{h,cpp}` | `leverPressSince()`, the lever press made after the cue |

Each stage is a `Trial` subclass with its own `begin()` and `update()`, built from the utilities in `utils/`.

## How a Trial Runs

`SessionRunner` creates a new trial object for every repetition of a timeline item, so member variables start fresh each trial. The sequence of calls is described in [Trial Cycle](../../../../docs/sessions-and-trials.md#trial-cycle).

`update()` runs once per display frame and returns without waiting or sleeping. `Timer` provides time-based checks, and an empty duration never expires. A trial is written as a state machine: an `enum class Phase` member, a `Timer`, and a `switch` in `update()`, as in `Stage03Trial`.

## Adding a Training Stage

1. Create `stage_0X_trial.h` and `stage_0X_trial.cpp` with a `Stage0XTrial` class that overrides `begin()` and `update()`. The closest existing stage is the starting point, and `utils/` provides the cue, lever press, and reward.

2. Return the stage from `createTrial()` in [../trial.cpp](../trial.cpp), and raise `kStageCount` in [../protocol.cpp](../protocol.cpp).

3. Add the stage to `TRAINING_STAGES` in `dashboard/src/lib/protocol.ts`, with the parameters it reads.

## The Trial Context

`TrialContext` ([../trial_context.h](../trial_context.h)) is the only interface a trial needs. Its header documents every function and the recording rules. Main methods:

* Inputs: `pressedAt()`
* Outputs: `setOutput()`, `pulse()`, `pulsing()`
* Displays: `showGrating()`, `clearDisplays()`
* Task events: `enterState()`, `goCue()`, `respond()`, `recordCue()`, `setCorrectChoice()`, `deliverWater()`, `rewardLick()`, `rewardFeedback()`, `errorFeedback()`
* Timing: `parameters()`, `item()`, `elapsed()`, `coinFlip()`, `complete()`

A change is accepted one [debounce](../../../../docs/device-architecture.md#input-debounce) period after its last edge, so a press that began just before the go cue can be seen after it. Compare `pressedAt()` with the time `goCue()` returned to ignore such presses, as `leverPressSince()` does.

The protocol parameters are listed in [shared/README.md](../../../../shared/README.md#parameters) and defined in `Parameters` in [../protocol.h](../protocol.h). A trial reads only the parameters that apply to its task. `limit()` converts a limit parameter to a `Timer` duration.
