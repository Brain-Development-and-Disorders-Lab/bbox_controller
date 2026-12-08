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

If `update()` finds a running session with no current trial, which can only follow a failed trial start, it logs an error and stops the session as `stopped`.

## Per-Frame Trial Cycle

For each trial:

1. `TrialContext::begin()` switches every output off, clears the displays, and starts a new record.
2. The trial's `begin()` is called once.
3. Every frame, `TrialContext::sample()` records the stimuli presented since the last frame, the input changes accepted by `Gpio::poll()`, and the output changes logged by `Gpio`. Then the trial's `update()` is called. Output pulses are ended by `Gpio`'s own thread at their deadlines, not in this step.
4. When the trial calls `complete()`, the runner records it in the same frame and starts the next trial.
5. `TrialContext::finish()` switches every output off, clears the displays, closes any open state, counts the trial in the statistics, and returns the record. `begin()`, `sample()`, and `finish()` are private to `SessionRunner`, so a trial cannot call them.

## Trial Context

`TrialContext` is the interface trials use.

| Area | Functions |
| --- | --- |
| Inputs | `pressed()`, `released()` (accepted this frame), `pressedAt()` (when the press began), `held()`, `anyLeverPressed()` |
| Outputs | `setOutput()`, `pulse()` (on, then off after a duration), `pulsing()` |
| Displays | `showImage()`, `fillDisplay()`, `clearDisplays()` |
| Task events | `enterState()`, `goCue()`, `respond()`, `deliverWater()`, `waterFlowing()`, `errorFeedback()` |
| Timing | `parameters()`, `item()`, `elapsed()`, `randomDuration()`, `complete()` |

* `goCue()` returns the time it recorded.
* `respond()` keeps only the first response in a trial. It takes an optional time, such as one from `pressedAt()`, and uses the current time if none is given.
* `deliverWater()` pulses the water valve for `valve_open_ms`, increments `n_rewards`, adds to the trial's valve time, and sets `feedbackType` to 1 if no feedback has been given.
* `errorFeedback()` sets `feedbackType` to -1 if no feedback has been given. It does not drive any output.
* The first stimulus shown sets `stimOn_times`. The first clear after it sets `stimOff_times`, or the trial end does if the stimulus is still showing. Both use the time the frame showing the change was presented.
* `randomDuration(min, max)` is uniform and inclusive. If `max` is less than `min`, it returns `min`.

## Statistics

| Counter | Counts |
| --- | --- |
| `n_trials` | Training trials that completed (the trial called `complete()`). Intervals, and a trial interrupted by stopping the session, are recorded but not counted. |
| `n_correct_trials` | Counted trials with `feedbackType` 1 |
| `n_nose_pokes`, `n_left_lever_presses`, `n_right_lever_presses` | Every activation of that input during the session, including during intervals |
| `n_rewards` | `deliverWater()` calls |

## Implemented Trials

Trials are created by `createTrial()` in `session/trial.cpp`.

| Item | Implementation | Parameters read |
| --- | --- | --- |
| `interval` | State `interval`. Waits `duration_ms`, then completes. | None |
| `training`, stage 1 | State `iti` for a random duration between `iti_minimum_ms` and `iti_maximum_ms`. Presses during this time are recorded but ignored. Then both lever lights turn on, state `response`, go cue. Waits with no time limit for a lever press that began at or after the go cue, and records the choice at the time of that press (the earlier press if both levers were accepted in the same frame). Then it turns the lights off, enters state `reward`, and opens the water valve for `valve_open_ms`. Completes when the valve closes. | `iti_minimum_ms`, `iti_maximum_ms`, `valve_open_ms` |
| `training`, stages 2–6 | Not implemented. A protocol containing any of them is rejected at `session_start`. | |

`response_limit_ms`, `cue_minimum_ms`, `cue_maximum_ms`, `hold_minimum_ms`, `hold_maximum_ms`, and `punishment_ms` are part of the protocol format but are not read by any implemented trial. `errorFeedback()` is not called by any implemented trial.
