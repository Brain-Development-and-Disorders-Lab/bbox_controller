# Sessions and Trials

* **Last Updated:** December 1, 2026
* **Versions Covered:** Device 1.4.0

How the device runs a session, in `device/src/session/`. Instructions for writing new trials are in [device/src/session/trials/README.md](../device/src/session/trials/README.md). Protocol parsing is covered in [Protocols](protocols.md) and the files written in [Data](data.md).

## Session Lifecycle

`SessionRunner::start()`:

1. Rejects an empty subject.
2. Checks every timeline item has an implementation. If one does not, the session is rejected before anything else changes.
3. Stops any running session.
4. Opens the session files. If they cannot be created, the session is rejected.
5. Resets the statistics, hides the on-screen connection text, and starts the first trial.

Each rejection is logged as an error. The device sends no other reply.

While running, the runner steps through the timeline, running each item `repeat` times. A new `Trial` object is created for each repetition. At the end of the timeline it either completes the session or, if `timeline.loop` is true, starts again from the first item. Trial numbers count from 0 across the whole session.

The session ends as:

| State | Cause |
| --- | --- |
| `completed` | The last repetition of the last item finished and the timeline does not loop |
| `stopped` | `session_stop`, a new `session_start`, or the device shutting down. The trial in progress is recorded with its end time set to the stop time. |

## Per-Frame Trial Cycle

For each trial:

1. `TrialContext::begin()` switches every output off, clears the displays, and starts a new record.
2. The trial's `begin()` is called once.
3. Every frame, `TrialContext::sample()` reads the inputs, records changes, ends expired output pulses, and records output changes. Then the trial's `update()` is called.
4. When the trial calls `complete()`, the runner records it in the same frame and starts the next trial.
5. `TrialContext::finish()` switches every output off, clears the displays, closes any open state, and returns the record.

## Trial Context

`TrialContext` is the interface trials use.

| Area | Functions |
| --- | --- |
| Inputs | `pressed()`, `released()` (changed this frame), `held()`, `anyLeverPressed()` |
| Outputs | `setOutput()`, `pulse()` (on, then off after a duration), `pulsing()` |
| Displays | `showImage()`, `fillDisplay()`, `clearDisplays()` |
| Task events | `enterState()`, `goCue()`, `respond()`, `deliverWater()`, `waterFlowing()`, `errorFeedback()` |
| Timing | `parameters()`, `item()`, `elapsed()`, `randomDuration()`, `complete()` |

* `respond()` keeps only the first response in a trial.
* `deliverWater()` pulses the water valve for `valve_open_ms`, increments `n_rewards`, adds to the trial's valve time, and sets `feedbackType` to 1 if no feedback has been given.
* `errorFeedback()` sets `feedbackType` to -1 if no feedback has been given. It does not drive any output.
* The first stimulus shown sets `stimOn_times`. The first clear after it sets `stimOff_times`, or the trial end does if the stimulus is still showing.
* `randomDuration(min, max)` is uniform and inclusive. If `max` is less than `min`, it returns `min`.

## Statistics

| Counter | Counts |
| --- | --- |
| `n_trials` | Finished training trials. Intervals are not counted. |
| `n_correct_trials` | Training trials with `feedbackType` 1 |
| `n_nose_pokes`, `n_left_lever_presses`, `n_right_lever_presses` | Every activation of that input during the session, including during intervals |
| `n_rewards` | `deliverWater()` calls |

## Implemented Trials

Trials are created by `createTrial()` in `session/trial.cpp`.

| Item | Implementation | Parameters read |
| --- | --- | --- |
| `interval` | State `interval`. Waits `duration_ms`, then completes. | None |
| `training`, stage 1 | State `iti` for a random duration between `iti_minimum_ms` and `iti_maximum_ms`. Presses during this time are recorded but ignored. Then both lever lights turn on, state `response`, go cue. Waits with no time limit for a lever press, records the choice (left if the left lever was pressed in that frame, otherwise right), turns the lights off, enters state `reward`, and opens the water valve for `valve_open_ms`. Completes when the valve closes. | `iti_minimum_ms`, `iti_maximum_ms`, `valve_open_ms` |
| `training`, stages 2–6 | Not implemented. A protocol containing any of them is rejected at `session_start`. | |

`response_limit_ms`, `cue_minimum_ms`, `cue_maximum_ms`, `hold_minimum_ms`, `hold_maximum_ms`, and `punishment_ms` are part of the protocol format but are not read by any implemented trial. `errorFeedback()` is not called by any implemented trial.
