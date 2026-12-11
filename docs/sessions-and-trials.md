# Sessions and Trials

How the device runs a session, in `device/src/session/`. Writing trials is covered in [Trials](../device/src/session/trials/README.md), the `TrialContext` interface in [trial_context.h](../device/src/session/trial_context.h), protocol parsing in [Protocols](protocols.md#device), and the files written in [Data](data.md).

## Session Lifecycle

`Application` first checks the `session_start` message: a `dashboard_version` equal to the device's version, a `dashboard_commit`, the protocol, the display settings, and a subject that is not blank. A message that fails a check is dropped and logged as `[Networking] Invalid message`, and the running session continues. It then stops any running hardware tests and calls `SessionRunner::start()`, which:

1. Stops any running session.
2. Prepares the displays and hides the on-screen connection text. If that fails, the session is rejected.
3. Opens the session files. If they cannot be created, the session is rejected.
4. Resets the statistics and starts the first trial.

Each rejection is logged as an error. The device sends no other reply.

The runner alternates a training trial of the protocol's stage with an interval trial, creating a new `Trial` object for each, until the session ends. Trial numbers count from 0 across the whole session, intervals included.

| End state | Cause |
| --- | --- |
| `completed` | `session_duration_min` has passed. At the session duration, the trial in progress is recorded with its end time set to the frame in which the duration passed, including that frame's input changes. |
| `stopped` | `session_stop`, a new `session_start`, the device shutting down, a trial that cannot be recorded, or an exception thrown by a trial. The trial in progress is recorded with its end time set to the stop time. After `session_stop`, a new `session_start`, or a shutdown, input changes and stimulus presentations in the frame of the stop are not recorded. |

If a trial cannot be written to the session files, for example when the disk is full, the device logs `[Storage] Unable to record trial N`, then `[Session] Stopping "<name>", unable to record trials`, and stops the session. Trials already written are kept.

If a trial's `begin()` or `update()` throws, the device logs `[Session] Stopping "<name>" after an error in trial N: <message>`, records the trial as interrupted, and stops the session. The device keeps running.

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
| `n_trials` | Training trials that completed (the trial called `complete()`). Intervals, and a trial interrupted by stopping or completing the session, are recorded but not counted. An interrupted trial has `interrupted` set in the session data. |
| `n_correct_trials` | Counted trials with `feedbackType` 1 |
| `n_rewards` | `deliverWater()` calls that opened the water valve |

The counters are sent in `session_state` and recorded as `NTRIALS`, `NTRIALS_CORRECT`, and `NREWARDS` in the task settings file.

## Stage Trial

`StageTrial` (`trials/stage_trial.cpp`) runs the protocol's [stage](../shared/README.md#stage) for every training trial. `IntervalTrial` enters state `interval`, waits `inter_trial_interval_ms` with all outputs off and the displays blank, then completes.

### Stimulus

The stimulus is shown at stimulus onset, with the go cue. A grating is shown on a random display (the other blank), chosen with `coinFlip()`. The generator is seeded randomly when the device starts. Tests fix the seed so the sides repeat. Horizontal bars have direction `Up`. Both are drawn as gratings with the default `Grating` settings otherwise.

* `vertical_only`: vertical bars on the stimulus display. Correct lever is on the same side.
* `vertical_and_horizontal`: a second `coinFlip()` picks vertical bars (correct lever same side) or horizontal bars (correct lever opposite side), giving four equally likely trial types. Requires `correct_lever`.
* `none`: nothing is shown and the go cue marks onset.

The stimulus display is recorded as `stimSide`. Each display's contrast is recorded as `contrastLeft` and `contrastRight`; only the stimulus display is set. With `correct_lever`, the correct lever is recorded as `correctChoice` — same side as `stimSide` for vertical bars, opposite side for horizontal bars. A trial corrected for bias records its required lever as `correctChoice`, see [Bias Correction](#bias-correction). Otherwise `correctChoice` is empty.

### Phases

A lick is a nose poke, and the port light is the nose light. Each phase switches the lever lights and port light to its settings when it starts. Limits of 0 are unlimited.

| Phase | State | Behavior |
| --- | --- | --- |
| Response | `response` | With `any_lever` or `correct_lever`. Waits up to `response_window_ms` for a lever press that began at or after the go cue, and records the choice at the time of that press (the earlier press if both levers were accepted in the same frame). A rewarded press gives reward feedback and starts reward retrieval. It clears the displays unless `keep_stimulus` is set. A press of the other lever with `correct_lever` or in a trial corrected for bias, or no press, is an error. |
| Reward retrieval | `reward_retrieval` | Opens the water valve for `valve_time_ms` and waits up to `retrieval_ms` for a lick that began after the reward, recorded as `rewardLick_times`. With `accept` `none` it starts at onset: the lick is the response, recorded in `response_times` with `choice` 0, and gives reward feedback, and no lick is an error. |
| Error timeout | `error_timeout` | After an error, if `error_timeout.enabled`. Waits `duration_ms` with all outputs off and the displays blank. |

An error clears the displays and gives error feedback. When reward retrieval or the error timeout ends, every output is switched off and the displays are cleared. The trial completes once the water valve has closed.

### Bias Correction

With `any_lever` and `response.bias_correction.enabled`, `SessionRunner` counts the left and right lever presses from the start of each training trial to the end of the interval trial after it: every press recorded in the two trials (`leftLeverPresses` and `rightLeverPresses`), in any phase. When one lever has at least `max_presses` presses and the other does not, the next training trial rewards only the opposite lever. When both levers have at least `max_presses`, or neither does, the next trial rewards either lever. The first training trial of a session is not corrected.

Only that one trial is corrected. Its own presses and its interval's are counted in the same way for the trial after it. In the corrected trial, the first lever press after the go cue is the response: the required lever is rewarded, and the other lever is an error, as with `correct_lever`. The stimulus side stays random and does not depend on the required lever. The required lever is recorded as `correctChoice`, so a non-empty `correctChoice` in an `any_lever` stage marks a corrected trial. The device log names each corrected trial and the presses that caused it.
