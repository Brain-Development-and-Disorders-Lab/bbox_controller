# Sessions and Trials

How the device runs a session, in `device/src/session/`. Writing trials is covered in [Trials](../device/src/session/trials/README.md), the `TrialContext` interface in [trial_context.h](../device/src/session/trial_context.h), protocol parsing in [Protocols](protocols.md#device), and the files written in [Data](data.md).

## Session Lifecycle

`SessionRunner::start()`:

1. Rejects an empty subject.
2. Stops any running session.
3. Prepares the displays and hides the on-screen connection text. If that fails, the session is rejected.
4. Opens the session files. If they cannot be created, the session is rejected.
5. Resets the statistics and starts the first trial.

Each rejection is logged as an error. The device sends no other reply.

The runner steps through the timeline, running each item `repeat` times with a new `Trial` object per repetition. At the end of the timeline it completes the session or, if `timeline.loop` is true, starts again from the first item. Trial numbers count from 0 across the whole session.

| End state | Cause |
| --- | --- |
| `completed` | The last repetition of the last item finished and the timeline does not loop, or `session_duration_min` has passed. At the session duration, the trial in progress is recorded with its end time set to the frame in which the duration passed. |
| `stopped` | `session_stop`, a new `session_start`, the device shutting down, a trial that cannot be recorded, or an exception thrown by a trial. The trial in progress is recorded with its end time set to the stop time. |

If a trial cannot be written to the session files, for example when the disk is full, the device logs `[Storage] Unable to record trial N`, then `[Session] Stopping "<name>", trials can no longer be recorded`, and stops the session. Trials already written are kept.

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
| `n_nose_pokes`, `n_left_lever_presses`, `n_right_lever_presses` | Every activation of that input during the session, including during intervals |
| `n_rewards` | `deliverWater()` calls |

## Implemented Trials

Training stages 1 to 4 and intervals are implemented. The time between trials comes from `interval` items.

Each training trial shows a cue grating on a random display at onset, which is the go cue. A same-hemisphere cue (vertical bars) is rewarded at the lever on its display's side, and an opposite-hemisphere cue (horizontal bars) at the lever on the other side. The grating uses the default `Grating` settings, except that an opposite-hemisphere cue has horizontal orientation and direction `Up`. A lick is a nose poke, and the water port light is the nose light.

`Cue::show()` records the cue's display and hemisphere as `cueSide` and `cueHemisphere`. Stages 3 and 4 record the lever the cue rewards as `correctChoice` when the cue is shown. Stages 1 and 2 reward any response and leave `correctChoice` empty. The grating's contrast on each display is recorded as `contrastLeft` and `contrastRight`. Stage 4 sets both.

A reward turns the port light on and opens the water valve for `water_reward_ms`. The light turns off at the first lick that began after the reward, or when the reward's time limit passes. The lick that turns the light off is recorded as `rewardLick_times`. The trial completes once the light is off and the valve has closed. A `reaction_window_ms` or `reward_retrieval_ms` of 0 is no limit.

| Item | Behavior | Parameters read |
| --- | --- | --- |
| `interval` | State `interval`. Waits `inter_trial_interval_ms`, then completes. | `inter_trial_interval_ms` |
| `training`, stage 1 | Same-hemisphere cue. State `response`, go cue, and a reward with `reaction_window_ms` as its time limit. The cue turns off with the port light. A lick within the reaction window is the response, recorded in `response_times` with `choice` 0, and gives reward feedback. No lick gives error feedback. | `reaction_window_ms`, `water_reward_ms` |
| `training`, stages 2 to 4 | Stages 2 and 3 show a same-hemisphere cue. Stage 4 shows either cue with equal probability, and the other hemisphere's grating on the other display. The vertical bars are on the correct lever's side. State `response` and go cue. Waits up to `reaction_window_ms` for a lever press that began at or after the go cue, and records the choice at the time of that press (the earlier press if both levers were accepted in the same frame). The press turns the gratings off. Stage 2 rewards either lever, stages 3 and 4 the correct lever. A rewarded press enters state `reward_retrieval` and starts a reward with `reward_retrieval_ms` as its time limit. An unrewarded press, or no press within the reaction window, turns the gratings off, gives error feedback, and completes the trial. | `reaction_window_ms`, `reward_retrieval_ms`, `water_reward_ms` |
