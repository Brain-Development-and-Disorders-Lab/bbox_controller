# Data

The files each session records on the device, and how *Sync Data* copies them to the dashboard computer.

The device records and streams raw data only. Accuracy, reaction-time averages, and similar measures are computed by the receiver. Every trial, including intervals and interrupted trials, is recorded.

Names follow IBL's ALF conventions: camelCase attributes, `_times` for seconds from session start, and IBL's names where an equivalent exists. Raw task data keys are snake_case like iblrig's.

## Storage Location

The device's data root is `~/bbox_data`, or `./bbox_data` if `HOME` is not set. Each session is written to:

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

* The date is the local date on the Pi's clock when the session starts. Check the Pi's date and time zone before running sessions (see [Prepare the Pi](setup-and-operation.md#1-prepare-the-pi)).
* `<NNN>` is one more than the highest numeric folder already present for that subject and date.
* `<subject>` is the subject entered in the dashboard. Control characters and the characters `\ / : * ? " < > |` are replaced with `_`, and a subject of `.` or `..` is written as `_`. Each spelling of a subject gets its own folder.

*Sync Data* copies these folders to the same paths under the dashboard's data directory, for example `Documents/Behavior Box/Data/Subjects/<subject>/<yyyy-mm-dd>/<NNN>/`.

## Session Files

| File | Written | Contents |
| --- | --- | --- |
| `_bbox_taskProtocol.raw.json` | At start | The protocol object as received, including the stage settings |
| `_bbox_taskSettings.raw.json` | At start, rewritten at end | Session settings and totals (below) |
| `_bbox_taskData.raw.jsonable` | One line per trial, flushed | One JSON object per trial (below) |
| `_ibl_trials.table.csv` | One row per trial, flushed | One row per trial (below) |
| `_ibl_licks.table.csv` | One row per lick, flushed with its trial | One row per lick (below) |

Each trial is written when it finishes, so a crash loses only the trial in progress. Intervals are written like training trials. If a trial cannot be written, the session stops (see [Sessions and Trials](sessions-and-trials.md#session-lifecycle)). If closing the session fails, the device logs `[Storage] Session in <folder> was not saved completely`. Trials already written are kept, and the final settings may be missing.

### Task Settings

`SUBJECT_NAME`, `SESSION_DATE`, `SESSION_NUMBER`, `SESSION_START_TIME`, `SESSION_END_TIME`, `SESSION_END_STATE` (`completed` or `stopped`), `PROTOCOL_NAME`, `SESSION_DURATION_MIN`, `DISPLAY` (the [display settings](stimuli.md#recording) and patch sizes), `NTRIALS`, `NTRIALS_CORRECT`, `NREWARDS`, `TOTAL_REWARD_VALVE_TIME`, `TOTAL_WATER_DELIVERED`, `DEVICE_VERSION`, `DEVICE_COMMIT`, `DASHBOARD_VERSION`, `DASHBOARD_COMMIT`, `TIMEBASE`. Counts are the [session statistics](sessions-and-trials.md#statistics).

`DEVICE_VERSION` and `DEVICE_COMMIT` are the device software that recorded the session, and `DASHBOARD_VERSION` and `DASHBOARD_COMMIT` the dashboard that started it. The two versions are always equal (see [Versions](building-and-releasing.md#versions)). A commit is the full commit hash for release builds, and `development` for other builds.

Water volume is not calculated. `TOTAL_WATER_DELIVERED`, `reward_amount`, and `rewardVolume` are always empty (`null` in JSON, `NaN` in the CSV).

Start and end times are local wall-clock times in ISO 8601 with microseconds. The end fields are `null` until the session ends.

### Task Data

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
| `interrupted` | `true` if the session stopped or completed before the trial completed |
| `reward_amount` | `null` |
| `behavior_data` | `Trial start timestamp`, `Trial end timestamp`, `States timestamps`, `Events timestamps`, `Stimuli` |

### Trials Table

Columns, in order. Columns ending in `_times` or numbered `intervals_` are seconds from session start. A missing value is `NaN`.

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
| `feedbackType` | 1 reward, -1 error feedback, `NaN` if none |
| `rewardVolume` | Always `NaN` |
| `contrastLeft`, `contrastRight` | Contrast of the first grating shown on the left and on the right display. A grating on `both` sets both. `NaN` if no grating was shown on that display. |
| `trialNum` | Trial number from 0 across the session |
| `trialType` | `training` or `interval` |
| `stimSide` | Display of the stimulus (vertical bars), `left` or `right`. `NaN` if no stimulus was shown. |
| `correctChoice` | The only lever press that is rewarded, -1 or 1. Set when the stage accepts only the correct lever, and in a trial corrected for bias (see [Bias Correction](sessions-and-trials.md#bias-correction)). `NaN` otherwise, and for intervals. |
| `valveOpen_times` | When the water valve first switched on in the trial |
| `rewardLick_times` | The lick that ended reward retrieval |
| `rewardValveTime` | Total seconds of valve opening requested for rewards. A pulse cut short when the trial ends is counted in full. |
| `nosePokes`, `leftLeverPresses`, `rightLeverPresses` | Activations of each input during the trial |
| `interrupted` | 1 if the session stopped or completed before the trial completed, otherwise 0 |

Times have six decimal places. Text columns are quoted.

### Licks Table

Columns: `times`, `trialNum`. One row per accepted nose poke press, in the order recorded, with `times` in seconds from session start (six decimal places) and the number of the trial it was recorded in. The rows of a trial are written when the trial is written. The file follows IBL's `licks.times` object.

### Values and Timebase

* Times are measured with a monotonic clock.
* CSV times and `behavior_data`'s `Trial start timestamp` and `Trial end timestamp` are seconds from session start.
* `States timestamps`, `Events timestamps`, and `Stimuli` times are seconds from trial start. Each state is a list of `[start, end]` pairs.
* States are `response`, `reward_retrieval`, and `error_timeout` in training trials, and `interval` in interval trials. A training trial enters only the states its stage and outcome reach.
* Events are named `<channel>_on` / `<channel>_off` for every input and output change, plus `go_cue` and `error_feedback`. Output changes caused by something other than the trial, such as simulator keys, are also recorded.
* Input events, including licks, are timed at the start of the change. An input must hold its new state for 10 ms to count (see [Input Debounce](device-architecture.md#input-debounce)). A change that began just before a trial started is recorded in that trial at a negative time. Changes that began before the session started are not recorded.
* Output events, including `valveOpen_times`, are timed when the output was switched. How events are timed is described in [Timing](device-architecture.md#timing).
* `response_time` in the task data is measured from `goCue_times`. `response_times - stimOn_times` is measured from the cue's presentation. The dashboard's [reaction time](statistics-plots.md#definitions) is measured from trial onset (`intervals_0`), so the two differ.
* Each `Stimuli` entry has `action` (`grating`, with the [`grating`](stimuli.md#gratings) shown, or `clear`), `display` (`left`, `right`, or `both`), `requested_time` (when the trial requested it), and `time` (when the frame showing it was presented, the latest of the displays for `both`). `time` is `null` if the stimulus was never presented, for example when it was requested in a trial's last frame or for a display that is not connected.
* `stimOn_times` and `stimOff_times` use the presentation times. `stimOnTrigger_times` and `stimOffTrigger_times` use the request times (`requested_time` in `Stimuli`). A stimulus still showing when the trial ends sets `stimOffTrigger_times` and `stimOff_times` to the trial's end, before the clear is presented. The display's own latency is not measured.
* A training trial with no response has `choice` 0 and `feedbackType` -1.
* Missing values are `NaN` in the CSV and `null` in JSON.

## Data Sync

Click *Sync Data* while connected to a device. The device sends every file the dashboard computer does not already have, and the dashboard saves each one to the same path under its data directory.

* Sync skips any file whose path already exists in the data directory, and never overwrites a file. A file that changed on the device after it was copied is not copied again.
* The session being recorded is skipped. Run *Sync Data* again once it ends.
* A sync stops if the device sends nothing for 30 seconds, if the files are not written within 30 seconds of the device finishing, or if the device disconnects. Files already written are kept, and running *Sync Data* again copies the rest.
* Only one sync per device can run at a time.
* Neither side deletes files. The device keeps every session until it is deleted from `~/bbox_data` by hand. Its free space is shown under *Device Information* when the dashboard connects.

How the device and dashboard exchange the files is described in [Dashboard Architecture](dashboard-architecture.md#data-sync).

### Sync Dialog

*Sync Data* opens a dialog that starts the sync and shows:

* The data directory the files are copied to, with *Open Folder* to open it in the file manager.
* A progress bar of files received out of the files the device listed.
* Each session in the sync (`<subject>/<date>/<number>`), as *Waiting*, the number of files received, or complete. Files outside a session folder are grouped as *Other files*.
* The session being recorded, if it was skipped.
* When the sync ends: the number of files copied and sessions they came from, the number already in the data directory (not replaced), any files that could not be written or were listed but not received, or the reason the sync failed.

The summary covers only the files in this sync. The dialog can be closed only once the sync has ended: when every file is written, when the sync stops (see above), or when it fails to start, for example if the data directory cannot be read.
