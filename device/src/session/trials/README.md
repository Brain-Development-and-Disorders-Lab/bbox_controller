# Trials

A trial is one run of a timeline item in a protocol. This folder holds the trial implementations. Each training stage is a class here, as is the interval.

The implemented trials and their behavior are listed in [Sessions and Trials](../../../../docs/sessions-and-trials.md#implemented-trials). Each is a class in this folder: `interval_trial.{h,cpp}` and `stage_01_trial.{h,cpp}`.

## How a Trial Runs

`SessionRunner` creates a new trial object for every repetition of a timeline item, so member variables start fresh each trial. The sequence of calls is described in [Trial Cycle](../../../../docs/sessions-and-trials.md#trial-cycle).

`update()` runs once per display frame. It must check state and return, never wait or sleep. Use `Timer` for anything time-based. A trial is written as a state machine: an `enum class Phase` member, a `Timer`, and a `switch` in `update()`.

## Adding a Training Stage

The dashboard already offers training stages 1 to 6. To implement stage X:

1. Create `stage_0X_trial.h`:

   ```cpp
   #pragma once

   #include "session/timer.h"
   #include "session/trial.h"

   // Training stage 0X: <one-line description of the task>
   class Stage0XTrial final : public Trial {
   public:
       void begin(TrialContext& context) override;
       void update(TrialContext& context) override;

   private:
       enum class Phase { Iti, Response, Reward };

       Phase phase_ = Phase::Iti;
       Timer timer_;
   };
   ```

2. Create `stage_0X_trial.cpp` with `begin()` and `update()`. `stage_01_trial.cpp` is a complete example.

3. Register the stage in `kStages` in [../trial.cpp](../trial.cpp):

   ```cpp
   #include "session/trials/stage_0X_trial.h"

   // ...

   const std::map<int, Factory> kStages = {
       {1, make<Stage01Trial>},
       {X, make<Stage0XTrial>},
   };
   ```

   A protocol that uses a stage not in `kStages` is rejected when the session starts.

4. Run `make mac`. New `.cpp` files are compiled automatically.

5. Test it in simulation mode: create a protocol in the dashboard that uses the stage, start a session, and use the keyboard to press levers and trigger the nose poke. Check the trial rows in `~/bbox_data/Subjects/<subject>/<date>/<NNN>/alf/_ibl_trials.table.csv`.

## The Trial Context

`TrialContext` ([../trial_context.h](../trial_context.h)) is the only interface a trial needs. Its header documents every function and the recording rules. Main methods:

* Inputs: `pressed()`, `pressedAt()`, `released()`, `held()`, `anyLeverPressed()`
* Outputs: `setOutput()`, `pulse()`, `pulsing()`
* Displays: `showImage()`, `fillDisplay()`, `clearDisplays()`
* Task events: `enterState()`, `goCue()`, `respond()`, `deliverWater()`, `errorFeedback()`
* Timing: `parameters()`, `item()`, `elapsed()`, `randomDuration()`, `complete()`

A change is accepted one [debounce](../../../../docs/device-architecture.md#input-debounce) period after its last edge, so a press that began just before the go cue can be seen after it. Compare `pressedAt()` with the time `goCue()` returned to ignore such presses, as `Stage01Trial` does.

The protocol parameters are listed in [shared/README.md](../../../../shared/README.md#parameters) and defined in `Parameters` in [../protocol.h](../protocol.h). A trial reads only the parameters that apply to its task. Adding a parameter requires changes in both applications: `Parameters` and its `NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE` line in `protocol.h`, and the parameter definitions in `dashboard/src/lib/protocol.ts` and `ProtocolParameters` in `dashboard/types/index.d.ts`.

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
