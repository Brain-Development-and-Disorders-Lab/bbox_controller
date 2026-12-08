# Data

* **Last Updated:** December 1, 2026
* **Versions Covered:** Dashboard 1.4.0, Device 1.4.0

Session data recorded on the device (`device/src/session/session_writer.cpp`, `device/src/storage/`) and copied to the dashboard (`dashboard/main.js`).

## Storage Location

The device's data root is `~/bbox_data`, or `./bbox_data` if `HOME` is not set. Each session is written to:

```text
Subjects/<subject>/<yyyy-mm-dd>/<NNN>/
├── raw_task_data_00/
│   ├── _bbox_taskProtocol.raw.json
│   ├── _bbox_taskSettings.raw.json
│   └── _bbox_taskData.raw.jsonable
└── alf/
    └── _ibl_trials.table.csv
```

* The date is the local date at session start.
* `<NNN>` is one more than the highest numeric folder already present for that subject and date.
* The characters `\ / : * ? " < > |` in the subject are replaced with `_`.

## Session Files

| File | Written | Contents |
| --- | --- | --- |
| `_bbox_taskProtocol.raw.json` | At start | The protocol object as received |
| `_bbox_taskSettings.raw.json` | At start, rewritten at end | Session settings and totals (below) |
| `_bbox_taskData.raw.jsonable` | One line per trial, flushed | One JSON object per trial (below) |
| `_ibl_trials.table.csv` | One row per trial, flushed | One row per trial (below) |

Each trial is written when it finishes, so a crash loses only the trial in progress. Intervals are written like training trials. A failed trial write or session close is logged as an error and the session continues, without that trial's record or the final settings. Invalid UTF-8 in the protocol, settings, and trial data JSON is replaced rather than causing the write to fail.

### Task Settings

`SUBJECT_NAME`, `SESSION_DATE`, `SESSION_NUMBER`, `SESSION_START_TIME`, `SESSION_END_TIME`, `SESSION_END_STATE` (`completed` or `stopped`), `PROTOCOL_NAME`, `PROTOCOL_LOOP`, `PARAMETERS`, `NTRIALS`, `NTRIALS_CORRECT`, `NREWARDS`, `TOTAL_REWARD_VALVE_TIME`, `TOTAL_WATER_DELIVERED` (always `null`), `TIMEBASE`.

Start and end times are local wall-clock times in ISO 8601 with microseconds. The end fields are `null` until the session ends.

### Task Data

| Field | Contents |
| --- | --- |
| `trial_num` | From 0 across the session |
| `timeline_item`, `item_repetition` | Item ID and repetition (from 0) |
| `trial_type`, `stage` | `training` or `interval`; stage or `null` |
| `parameters` | Parameters after the item's overrides |
| `response_side` | Same as `choice` |
| `response_time` | Response time minus go cue time, or `null` |
| `trial_correct` | `true` if `feedbackType` is 1, `false` if -1, `null` if no feedback |
| `reward_valve_time` | Seconds the valve was opened for rewards |
| `reward_amount` | Always `null` |
| `behavior_data` | `Trial start timestamp`, `Trial end timestamp`, `States timestamps`, `Events timestamps`, `Stimuli` |

### Trials Table

Columns: `intervals_0`, `intervals_1`, `stimOn_times`, `stimOff_times`, `goCue_times`, `response_times`, `choice`, `feedback_times`, `feedbackType`, `rewardVolume`, `trialNum`, `timelineItem`, `itemRepetition`, `trialType`, `stage`, `rewardValveTime`, `nosePokes`, `leftLeverPresses`, `rightLeverPresses`.

Times have six decimal places. Text columns are quoted.

### Values and Timebase

* Times are measured with a monotonic clock.
* CSV times and `behavior_data`'s `Trial start timestamp` and `Trial end timestamp` are seconds from session start.
* `States timestamps`, `Events timestamps`, and `Stimuli` times are seconds from trial start. Each state is a list of `[start, end]` pairs.
* Events are named `<channel>_on` / `<channel>_off` for every input and output change, plus `go_cue` and `error_feedback`. Output changes made outside the trial (hardware tests, simulator keys) are recorded too.
* Input events are debounced and timed at the edge that started the change, from the kernel's timestamp (see [Device Architecture](device-architecture.md#input-timing-and-debounce)). A change is accepted one debounce period after its last edge, so a change that began just before a trial started is recorded in that trial at a negative time. Changes that began before the session started are not recorded.
* `response_times` is the time of the press that made the response.
* Output events are timed when the pin was set. A pulse, such as the water valve, ends at its deadline rather than at the next frame.
* Each `Stimuli` entry has `action` (`image`, `fill`, or `clear`), `display` (`left`, `right`, or `both`), `requested_time` (when the trial requested it), and `time` (when the frame showing it was presented, the latest of the displays for `both`). `time` is `null` if the stimulus was never presented, for example when it was requested in a trial's last frame or for a display that is not connected.
* `stimOn_times` and `stimOff_times` use the presentation times. A stimulus still showing when the trial ends sets `stimOff_times` to the trial's end, before the clear is presented.
* `choice` is -1 for left, 1 for right, 0 for a training trial with no response, and `NaN` for intervals.
* `feedbackType` is 1 for reward, -1 for error feedback, and `NaN` if none was given.
* Missing values are `NaN` in the CSV and `null` in JSON. `rewardVolume` is never set.

## Data Sync

1. The dashboard lists every file under `<data directory>/Subjects/`, as paths relative to the data directory.
2. It sends `data_sync` with that list as `exclude`.
3. The device lists every file under its data root in sorted order, skips those named in `exclude` and those inside the session currently being recorded, and sends each remaining file as a `data_file` message containing the whole file as a string. It then sends `data_sync_complete`. Files are sent from the main loop, up to 256 KiB per frame and at least one file, so a large sync does not delay input handling, a running session, or the displays. A `data_sync` received while one is in progress restarts it with the new `exclude` list.
4. The dashboard writes each file to the same relative path under its data directory. It rejects paths that resolve outside the data directory and never overwrites an existing file.
5. The dashboard reports how many files were written and lists any that failed.

Behavior to be aware of:

* Exclusion is by path only, so a file that has changed on the device but already exists on the dashboard is not sent again.
* The dashboard abandons the sync if 30 seconds pass without a message from the device, or if the device disconnects.
* Only one sync per device can run at a time.
* `data_file` messages are broadcast, so other connected dashboards also receive them and ignore them.
* `contents` is a JSON string, so bytes in a file that are not valid UTF-8 are sent as U+FFFD replacement characters. Session files are text, so this only affects files placed in the data folder by other means.
* The device never deletes its own copies.
