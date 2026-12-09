# Trials

A trial is one run of a timeline item in a protocol. This folder holds the trial implementations. Each training stage is a class here, as is the interval.

The implemented trials and their behavior are listed in [Sessions and Trials](../../../../docs/sessions-and-trials.md#implemented-trials).

| File | Contents |
| --- | --- |
| `interval_trial.{h,cpp}` | `IntervalTrial`, the `interval` timeline item |
| `stage_01_trial.{h,cpp}` | `Stage01Trial`, training stage 1 |
| `stage_02_trial.h`, `stage_03_trial.h`, `stage_04_trial.h` | Training stages 2 to 4, each a `LeverTrial` with its rewarded levers and cues |
| `lever_trial.{h,cpp}` | `LeverTrial`, the lever task shared by stages 2 to 4 |
| `cue.{h,cpp}` | `Cue`, the grating shown at onset and the lever it rewards |
| `reward_retrieval.{h,cpp}` | `RewardRetrieval`, the port light and water delivery that end at a lick |

## How a Trial Runs

`SessionRunner` creates a new trial object for every repetition of a timeline item, so member variables start fresh each trial. The sequence of calls is described in [Trial Cycle](../../../../docs/sessions-and-trials.md#trial-cycle).

`update()` runs once per display frame and returns without waiting or sleeping. `Timer` provides time-based checks, and an empty duration never expires. A trial is written as a state machine: an `enum class Phase` member, a `Timer`, and a `switch` in `update()`, as in `LeverTrial`.

## Adding a Training Stage

1. A stage that is a variation of the lever task is a `LeverTrial` subclass in `stage_0X_trial.h`:

   ```cpp
   #pragma once

   #include "session/trials/lever_trial.h"

   // Training stage 0X: <one-line description of the task>
   class Stage0XTrial final : public LeverTrial {
   public:
       Stage0XTrial() : LeverTrial(RewardedLever::Correct, Cues::EitherHemisphere) {}
   };
   ```

   Another task is a `Trial` subclass with its own `begin()` and `update()` in `stage_0X_trial.{h,cpp}`, as `Stage01Trial` is. `Cue` and `RewardRetrieval` provide the cue and the reward.

2. Register the stage in `kStages` in [../trial.cpp](../trial.cpp):

   ```cpp
   #include "session/trials/stage_0X_trial.h"

   // ...

   const std::map<int, Factory> kStages = {
       // ...
       {X, make<Stage0XTrial>},
   };
   ```

   A protocol that uses a stage not in `kStages` is rejected when the session starts.

3. Add the stage to `TRAINING_STAGES` in `dashboard/src/lib/protocol.ts`, with the parameters it reads.

4. Run `make mac`. New `.cpp` files are compiled automatically.

5. Test it in simulation mode: create a protocol in the dashboard that uses the stage, start a session, and use the keyboard to press levers and trigger the nose poke. Check the trial rows in `~/bbox_data/Subjects/<subject>/<date>/<NNN>/alf/_ibl_trials.table.csv`.

## The Trial Context

`TrialContext` ([../trial_context.h](../trial_context.h)) is the only interface a trial needs. Its header documents every function and the recording rules. Main methods:

* Inputs: `pressed()`, `pressedAt()`, `released()`, `held()`, `anyLeverPressed()`
* Outputs: `setOutput()`, `pulse()`, `pulsing()`
* Displays: `showGrating()`, `clearDisplays()`
* Task events: `enterState()`, `goCue()`, `respond()`, `deliverWater()`, `rewardFeedback()`, `errorFeedback()`
* Timing: `parameters()`, `item()`, `elapsed()`, `coinFlip()`, `complete()`

A change is accepted one [debounce](../../../../docs/device-architecture.md#input-debounce) period after its last edge, so a press that began just before the go cue can be seen after it. Compare `pressedAt()` with the time `goCue()` returned to ignore such presses, as `LeverTrial` does.

The protocol parameters are listed in [shared/README.md](../../../../shared/README.md#parameters) and defined in `Parameters` in [../protocol.h](../protocol.h). A trial reads only the parameters that apply to its task. `limit()` converts a limit parameter to a `Timer` duration. Adding a parameter requires changes in both applications: `Parameters` and its `NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE` line in `protocol.h`, and the parameter definitions in `dashboard/src/lib/protocol.ts` and `ProtocolParameters` in `dashboard/types/index.d.ts`.

## Adding a Trial Type

Training stages cover most tasks. A new type is needed only for a timeline item that is not a training stage and needs its own fields, as the interval does with `duration_ms`.

On the device:

1. Add a value to `TrialType` in [../protocol.h](../protocol.h) and its name to `trialTypeName()` and `parseTrialType()` in [../protocol.cpp](../protocol.cpp).
2. Read any fields specific to the type in `parseProtocol()`, and add them to `TimelineItem`.
3. Create the trial class in this folder and return its factory from `factory()` in [../trial.cpp](../trial.cpp), as `IntervalTrial` is. Trials are default-constructed and read their settings from `context.item()` in `begin()`.
4. Check the places that treat training trials specially. `TrialContext::begin()` sets the no-go choice, and `TrialContext::finish()` counts trials in the statistics, both only for `TrialType::Training`.

In the dashboard:

1. Add a type to `TimelineItem` in `dashboard/types/index.d.ts`.
2. Add a schema to the `TimelineItemSchema` union in `dashboard/src/lib/protocol.ts`.
3. Add it to the timeline editor in `dashboard/src/components/ProtocolEditDialog` and `ProtocolTimeline`.

Then add the type to the protocol file format in [shared/README.md](../../../../shared/README.md).
