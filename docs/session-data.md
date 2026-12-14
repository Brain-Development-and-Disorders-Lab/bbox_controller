# Session Data

Where session data is stored, and what each file contains. Copying it to the dashboard computer is described in [Copying Session Data](dashboard.md#copying-session-data).

The device records raw data only. Accuracy, reaction-time averages, and similar measures are not in the files. Every trial is recorded, including inter-trial intervals and interrupted trials.

Names follow IBL's ALF conventions: camelCase attributes, `_times` for seconds from session start, and IBL's names where an equivalent exists. Raw task data keys are snake_case like iblrig's.

## Storage Location

The device stores data in `~/bbox_data` on the Pi. Each session is written to:

```text
Subjects/<subject>/<yyyy-mm-dd>/<NNN>/
├── raw_task_data_00/
│   ├── _bbox_taskProtocol.raw.json
│   ├── _bbox_taskSettings.raw.json
│   └── _bbox_taskData.raw.jsonable
└── alf/
    ├── _ibl_trials.table.csv
    └── _ibl_licks.table.csv
```

* `<yyyy-mm-dd>` is the local date on the Pi's clock when the session starts.
* `<NNN>` is one more than the highest numbered folder already present for that subject and date, starting at `001`.
* `<subject>` is the subject entered in the dashboard. Control characters and the characters `\ / : * ? " < > |` are replaced with `_`, and a subject of `.` or `..` is written as `_`. Each spelling of a subject gets its own folder.

*Sync Data* copies these folders to the same paths under the data directory, for example `Documents/Behavior Box/Data/Subjects/<subject>/<yyyy-mm-dd>/<NNN>/`.

## Session Files

| File | Written | Contents |
| --- | --- | --- |
| `_bbox_taskProtocol.raw.json` | At start | The [protocol file](dashboard.md#protocol-file) the session ran |
| `_bbox_taskSettings.raw.json` | At start, rewritten at end | Session settings and totals |
| `_bbox_taskData.raw.jsonable` | One line per trial | One JSON object per trial |
| `_ibl_trials.table.csv` | One row per trial | The trials table |
| `_ibl_licks.table.csv` | With each trial | One row per lick |

Each trial is written when it ends. A crash loses only the trial in progress. Inter-trial intervals are written as trials. If a trial cannot be written, the session stops. If the session cannot be closed, the *Console* shows `[Storage] Session in <folder> was not saved completely`. Trials already written are kept, and the end fields of the task settings may be missing.

### Task Settings

`_bbox_taskSettings.raw.json` holds:

| Key | Contents |
| --- | --- |
| `SUBJECT_NAME`, `SESSION_DATE`, `SESSION_NUMBER` | The session's folder |
| `SESSION_START_TIME`, `SESSION_END_TIME` | Local wall-clock times in ISO 8601 with microseconds. The end time is `null` until the session ends. |
| `SESSION_END_STATE` | `completed` or `stopped` (see [How a Session Ends](dashboard.md#how-a-session-ends)), `null` until the session ends |
| `PROTOCOL_NAME`, `SESSION_DURATION_MIN` | From the protocol |
| `DISPLAY` | `settings`: the [display settings](#display-settings). `refresh_hz`: the refresh rate. `geometry`: for `left` and `right`, the `px_per_deg`, `radius_px`, and `border_px` used, or `null` for a display that is not connected. |
| `NTRIALS` | Training trials that completed. Inter-trial intervals, and a trial interrupted by the session ending, are not counted. |
| `NTRIALS_CORRECT` | Counted trials with `feedbackType` 1 |
| `NREWARDS` | Times the water valve was opened for a reward |
| `TOTAL_REWARD_VALVE_TIME` | Seconds of valve opening requested for rewards |
| `TOTAL_WATER_DELIVERED` | Always `null`. Water volume is not calculated. |
| `DEVICE_VERSION`, `DEVICE_COMMIT` | The device software that recorded the session |
| `DASHBOARD_VERSION`, `DASHBOARD_COMMIT` | The dashboard that started the session. The version always equals `DEVICE_VERSION`. |
| `TIMEBASE` | The timebase of the session's times: seconds from `SESSION_START_TIME`, measured with the device's monotonic clock |

A commit is the full commit hash for release builds, and `development` for other builds.

#### Display Settings

`DISPLAY.settings` uses these keys, set in [Display Settings](dashboard.md#display-settings):

| Key | Setting |
| --- | --- |
| `left.eye_distance_cm`, `right.eye_distance_cm` | Eye-to-Screen Distance |
| `left.radius_deg`, `right.radius_deg` | Stimulus Radius |
| `brightness_percent` | Brightness |
| `border_width_deg` | Border Width |
| `border_color` | Border Color, `black` or `white` |

### Task Data

`_bbox_taskData.raw.jsonable` has one JSON object per line, one per trial:

| Field | Contents |
| --- | --- |
| `trial_num` | From 0 across the session |
| `trial_type` | `training` or `interval` |
| `stim_side` | `stimSide`, or `null` |
| `correct_choice` | `correctChoice`, or `null` |
| `response_side` | Same as `choice` |
| `response_time` | Response time minus go cue time (`response_times` minus `goCue_times`), or `null` |
| `trial_correct` | `true` if `feedbackType` is 1, `false` if -1, `null` if no feedback |
| `reward_valve_time` | Seconds of valve opening requested for rewards. A pulse cut short when the trial ends is counted in full. |
| `interrupted` | `true` if the session ended before the trial completed |
| `reward_amount` | Always `null` |
| `behavior_data` | `Trial start timestamp`, `Trial end timestamp`, `States timestamps`, `Events timestamps`, `Stimuli` |

In `behavior_data`:

* `States timestamps` lists each state the trial entered, as `[start, end]` pairs in seconds from trial start. States are `response`, `reward_retrieval`, and `error_timeout` in training trials, and `interval` in interval trials. A training trial enters only the states its stage and outcome reach.
* `Events timestamps` lists event times in seconds from trial start. Events are named `<channel>_on` and `<channel>_off` for every input and output change, plus `go_cue` and `error_feedback`. Channels are `left_lever`, `right_lever`, `nose_poke`, `left_lever_light`, `right_lever_light`, `nose_light`, and `water_valve`.
* `Stimuli` lists each change to the displays. Each entry has `action` (`grating` or `clear`), `display` (`left`, `right`, or `both`), `requested_time` (when the trial requested it), and `time` (when the frame showing it was presented, the latest of the displays for `both`). A `grating` entry also has the `grating` shown: `motion`, `orientation`, `direction`, `spatial_frequency_cpd`, `temporal_frequency_hz`, `contrast`, `phase_deg`, and `wave` (see [Gratings](device.md#gratings)). `time` is `null` if the change was never presented, for example when it was requested in a trial's last frame or for a display that is not connected.

### Trials Table

`_ibl_trials.table.csv` has one row per trial, with these columns in order. Columns ending in `_times` or numbered `intervals_` are seconds from session start. Times have six decimal places, and text columns are quoted. A missing value is `NaN`.

| Column | Definition |
| --- | --- |
| `intervals_0`, `intervals_1` | Trial start and end |
| `stimOnTrigger_times` | When the trial requested its first grating |
| `stimOn_times` | When the first grating was presented |
| `stimOffTrigger_times` | When the trial requested the first clear after a grating. The trial's end if the displays were never cleared. |
| `stimOff_times` | When the first clear after a grating was presented. The trial's end if the displays were never cleared. |
| `goCue_times` | When the trial issued the go cue |
| `response_times` | Time of the press or lick that made the response |
| `choice` | -1 left, 1 right, 0 no response (training trial), `NaN` for intervals |
| `feedback_times` | When feedback was given |
| `feedbackType` | 1 reward, -1 error, `NaN` if none |
| `rewardVolume` | Always `NaN` |
| `contrastLeft`, `contrastRight` | Contrast of the first grating shown on the left and on the right display. A grating on `both` displays sets both. `NaN` if no grating was shown on that display. |
| `trialNum` | Trial number from 0 across the session |
| `trialType` | `training` or `interval` |
| `stimSide` | Display of the stimulus, `left` or `right`. `NaN` if no stimulus was shown. |
| `correctChoice` | The only lever press that is rewarded, -1 or 1. Set when the correct response is *Corresponding Lever*, and in a trial corrected for bias (see [Bias Correction](dashboard.md#bias-correction)). A value in a stage with *Any Lever* marks a corrected trial. `NaN` otherwise, and for intervals. |
| `valveOpen_times` | When the water valve first opened in the trial |
| `rewardLick_times` | The lick that ended the reward phase |
| `rewardValveTime` | Total seconds of valve opening requested for rewards. A pulse cut short when the trial ends is counted in full. |
| `nosePokes`, `leftLeverPresses`, `rightLeverPresses` | Activations of each input during the trial |
| `interrupted` | 1 if the session ended before the trial completed, otherwise 0 |

A training trial that ends with no response has `choice` 0 and `feedbackType` -1. A trial interrupted before a response has `choice` 0 and `feedbackType` `NaN`.

### Licks Table

`_ibl_licks.table.csv` has the columns `times` and `trialNum`: one row per nose poke, in the order recorded, with `times` in seconds from session start (six decimal places) and the number of the trial it was recorded in. The file follows IBL's `licks.times` object.

### Values and Timebase

* Times are measured with a monotonic clock, in seconds.
* CSV times, `Trial start timestamp`, and `Trial end timestamp` are from session start. `States timestamps`, `Events timestamps`, and `Stimuli` times are from trial start.
* Input events, including licks and lever presses, are timed at the start of the change, from the kernel's timestamp of the GPIO edge. An input must hold its new state for 10 ms to count. Shorter changes are ignored.
* A change that began just before a trial started is recorded in that trial at a negative time. Changes that began before the session started are not recorded.
* Output events, including `valveOpen_times`, are timed when the output was switched. Changes not made by the trial, such as the simulator's keys, are also recorded.
* `stimOn_times` and `stimOff_times` are the times the frame was presented. `stimOnTrigger_times` and `stimOffTrigger_times` are the request times. A stimulus still showing when the trial ends sets `stimOffTrigger_times` and `stimOff_times` to the trial's end.
* The display frame rate does not limit the precision of input and output times.
* `response_time` in the task data is measured from `goCue_times`. `response_times - stimOn_times` is measured from the stimulus's presentation. The dashboard's [reaction time](dashboard.md#definitions) is measured from trial onset (`intervals_0`).
* Missing values are `NaN` in the CSV and `null` in JSON.
