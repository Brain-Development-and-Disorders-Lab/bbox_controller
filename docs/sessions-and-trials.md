# Sessions and Trials

How the device runs a session, in `device/src/session/`. Writing new trials is covered in [device/src/session/trials/README.md](../device/src/session/trials/README.md), the `TrialContext` interface in [trial_context.h](../device/src/session/trial_context.h), protocol parsing in [Protocols](protocols.md), and the files written in [Data](data.md).

## Session Lifecycle

`SessionRunner::start()`:

1. Rejects an empty subject.
2. Checks every timeline item has an implementation. If one does not, the session is rejected before anything else changes.
3. Stops any running session.
4. Opens the session files. If they cannot be created, the session is rejected.
5. Resets the statistics, hides the on-screen connection text, and starts the first trial.

Each rejection is logged as an error. The device sends no other reply.

The runner steps through the timeline, running each item `repeat` times with a new `Trial` object per repetition. At the end of the timeline it completes the session or, if `timeline.loop` is true, starts again from the first item. Trial numbers count from 0 across the whole session.

| End state | Cause |
| --- | --- |
| `completed` | The last repetition of the last item finished and the timeline does not loop |
| `stopped` | `session_stop`, a new `session_start`, the device shutting down, or a trial that cannot be recorded. The trial in progress is recorded with its end time set to the stop time. |

If a trial cannot be written to the session files, for example when the disk is full, the device logs `[Storage] Unable to record trial N`, then `[Session] Stopping "<name>", trials can no longer be recorded`, and stops the session. Trials already written are kept.

## Trial Cycle

For each trial:

1. `TrialContext::begin()` switches every output off, clears the displays, and starts a new record.
2. The trial's `begin()` is called once.
3. Every frame, `TrialContext::sample()` records the stimuli presented since the last frame, the input changes accepted by `Gpio::poll()`, and the output changes logged by `Gpio`. Then the trial's `update()` is called.
4. When the trial calls `complete()`, the runner records it in the same frame and starts the next trial.
5. `TrialContext::finish()` switches every output off, clears the displays, closes any open state, counts the trial in the statistics, and returns the record.

`begin()`, `sample()`, and `finish()` are private to `SessionRunner`.

## Statistics

| Counter | Counts |
| --- | --- |
| `n_trials` | Training trials that completed (the trial called `complete()`). Intervals, and a trial interrupted by stopping the session, are recorded but not counted. |
| `n_correct_trials` | Counted trials with `feedbackType` 1 |
| `n_nose_pokes`, `n_left_lever_presses`, `n_right_lever_presses` | Every activation of that input during the session, including during intervals |
| `n_rewards` | `deliverWater()` calls |

## Implemented Trials

Only training stage 1 and intervals are implemented. The dashboard allows stages 1 to 6, and a session containing stages 2 to 6 is rejected when it starts. No implemented trial shows [stimuli](stimuli.md) or gives error feedback.

| Item | Behavior | Parameters read |
| --- | --- | --- |
| `interval` | State `interval`. Waits `duration_ms`, then completes. | None |
| `training`, stage 1 | State `iti` for a random duration between `iti_minimum_ms` and `iti_maximum_ms`. Presses during this time are recorded but ignored. Then both lever lights turn on, state `response`, go cue. Waits with no time limit for a lever press that began at or after the go cue, and records the choice at the time of that press (the earlier press if both levers were accepted in the same frame). Then it turns the lights off, enters state `reward`, and opens the water valve for `valve_open_ms`. Completes when the valve closes. | `iti_minimum_ms`, `iti_maximum_ms`, `valve_open_ms` |

The other six [parameters](../shared/README.md#parameters) are not read by any implemented trial.
