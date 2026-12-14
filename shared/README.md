# Shared Definitions

Definitions used by both the device and the dashboard.

| File | Contents |
| --- | --- |
| `commands.json` | Names of the commands the dashboard can send, in `TEST_COMMANDS`, `SESSION_COMMANDS`, and `DATA_COMMANDS`. The dashboard's test rows send only the commands in `TEST_COMMANDS`. |
| `protocols/example.json` | An example protocol file |

## Messages

### Transport

* The device runs a WebSocket server bound to `0.0.0.0`, on port `8765` by default. Per-message compression is disabled.
* The dashboard's main process opens one client connection per device to `ws://<host>:<port>`.
* Each message is a single JSON object sent as a text frame. Messages from the dashboard have a `command` field, and messages from the device have a `type` field.
* Several dashboards can be connected to one device. The device accepts commands from all of them and sends every message to all of them.
* The device drops a message that is not a JSON object and logs its size.
* The dashboard validates device messages with Zod schemas. Unknown types and messages that fail validation are logged and dropped. Extra fields are ignored.
* Security properties are in [Limitations](../docs/architecture.md#limitations).

### Dashboard to Device

A message with a missing or mistyped field, an invalid protocol, or invalid display settings is logged as `[Networking] Invalid message for command "<command>": <reason>` and dropped. The device logs a warning for an unknown command and otherwise ignores it. Errors reach the dashboard only as `log` messages.

| Command | Fields | Description |
| --- | --- | --- |
| `session_start` | `subject` (string), `protocol` (protocol file object), `display_settings` ([display settings](../docs/stimuli.md#display-settings) object), `dashboard_version` (string), `dashboard_commit` (string) | Starts a session. The device checks that `dashboard_version` equals its own version, and checks the commit, the protocol, the display settings, and the subject. `dashboard_version` and `dashboard_commit` are recorded in the session's task settings file (see [Versions](../docs/building-and-releasing.md#versions)). If a check fails, the running session is left running and the device sends no reply. Otherwise it stops any running session, which sends that session's final `session_state`, prepares the displays, creates the session files, and sends `session_state` as the first trial starts. If the displays or files fail, an error is logged and the new session does not start. See [Session Lifecycle](../docs/sessions-and-trials.md#session-lifecycle). |
| `session_stop` | None | Stops the running session. The trial in progress is recorded. |
| `data_sync` | `exclude` (array of strings) | Requests every data file not named in `exclude`. Names are paths relative to the device's data folder, such as `Subjects/M001/2026-10-22/001/alf/_ibl_trials.table.csv`. The device replies with `data_sync_started`, then `data_file` messages, then `data_sync_complete`. See [Data Sync](../docs/dashboard-architecture.md#data-sync). |
| `test_water_delivery` | `parameter` (integer, ms) | Opens the water valve for `parameter` milliseconds |
| `test_led_levers` | `parameter` (integer, ms) | Turns both lever lights on for `parameter` milliseconds |
| `test_led_port` | `parameter` (integer, ms) | Turns the nose light on for `parameter` milliseconds |
| `test_displays` | `parameter` (integer, ms), `display_settings` ([display settings](../docs/stimuli.md#display-settings) object) | Shows a [test grating](../docs/stimuli.md#display-test) on each display for `parameter` milliseconds |
| `test_input_levers` | `parameter` (ignored) | Passes once each lever has been pressed, not necessarily together, or fails after 10 seconds |
| `test_input_ir` | `parameter` (ignored) | Passes once the nose poke is triggered, or fails after 10 seconds |

Output tests pass when their duration ends. Sending a test command while that test is running restarts it. The device replies `failed` to a test with a duration outside the [pulse limit](../docs/device-architecture.md#safety), or sent while a session is running. Starting a session fails any running tests.

### Device to Dashboard

| Type | Fields | Description |
| --- | --- | --- |
| `device_info` | `version`, `simulated`, `hostname`, `os`, `started_at`, `storage_free_bytes` | Sent when a dashboard connects (see [On Connection](#on-connection)). `hostname` excludes any `.local` suffix. `started_at` is milliseconds since the Unix epoch. `storage_free_bytes` is the free space on the data drive at connection time, or -1 if it cannot be read. |
| `log` | `level`, `timestamp`, `message` | A device log message. `level` is `trace`, `debug`, `info`, `success`, `warning`, `error`, or `critical`, and `timestamp` is milliseconds since the Unix epoch. |
| `test_state` | `test`, `state` | A hardware test changed state. `state` is `running`, `passed`, or `failed`. |
| `input_state` | `state` | The state of every input and output, as an object of booleans keyed `left_lever`, `right_lever`, `nose_poke`, `left_lever_light`, `right_lever_light`, `nose_light`, and `water_valve`. Sent when any of them changes. |
| `session_state` | `state`, `protocol_name`, `subject`, `session_path`, `session_elapsed_ms`, `trial`, `statistics` | The session's progress. Sent when a trial starts, when statistics change, and when the session ends. See below. |
| `trial_record` | `trial`, `states`, `events` | A finished trial, its states, and its events. Missing values are `null` and `interrupted` is a boolean. Sent after each trial is recorded: training, interval, and interrupted trials. See below. |
| `input_event` | `event`, `time`, `trial_num`, `state` | An input change recorded in a trial. Sent for every input change. See below. |
| `data_sync_started` | `files` (array of strings), `skipped_session` (string) | Sent in reply to `data_sync`, before any `data_file`. `files` names every file the device will send, in the order sent. A file that cannot be read when its turn comes is skipped. `skipped_session` is the folder of the session being recorded, whose files are not sent, or empty. |
| `data_file` | `name`, `contents` | One data file, in reply to `data_sync`. `name` is its path relative to the data folder, and `contents` is the file's text. Invalid UTF-8 is replaced with U+FFFD. |
| `data_sync_complete` | `error` (optional) | All files for a `data_sync` have been sent. The dashboard reports the sync as failed if `error` is present. The device never sets `error`. |

#### `session_state` Fields

| Field | Description |
| --- | --- |
| `state` | `idle`, `running`, `completed`, or `stopped` |
| `protocol_name` | Name of the protocol, empty before the first session |
| `subject` | Subject of the session, empty before the first session |
| `session_path` | The folder of the last session started, relative to the data folder, such as `Subjects/M001/2026-10-22/001`. Empty before the first session. A session that fails to start does not change it. |
| `session_elapsed_ms` | Time since the session started, measured when the message was sent |
| `trial` | While running, an object with `trial_num` (from 0), `trial_type` (`training` or `interval`), and `elapsed_ms`. Otherwise `null`. |
| `statistics` | `n_trials`, `n_correct_trials`, `n_rewards`, see [Statistics](../docs/sessions-and-trials.md#statistics) |

#### `trial_record` and `input_event` Fields

The device sends raw data only. Accuracy, reaction-time averages, and similar measures are computed by the receiver.

| Message | Field | Description |
| --- | --- | --- |
| `trial_record` | `trial` | The trial's row of the trials table. `trialNum` identifies the trial. |
| `trial_record` | `states` | The trial's `States timestamps` from the task data file: an object keyed by state name, such as `response` or `reward_retrieval`, each a list of `[start, end]` pairs in seconds from the trial's start (`intervals_0`), one per entry into the state. States not entered in the trial are absent. |
| `trial_record` | `events` | The trial's `Events timestamps` from the task data file: an object keyed by event name, such as `nose_poke_on` or `left_lever_on`, each a list of seconds from the trial's start (`intervals_0`). Events not recorded in the trial are absent. |
| `input_event` | `event` | The event name as recorded in the trial's `Events timestamps`, such as `nose_poke_on` or `left_lever_off` |
| `input_event` | `time` | Seconds from session start at the change's first edge. A change that began before the trial started and was accepted in it has a time before the trial's `intervals_0`. |
| `input_event` | `trial_num` | The trial the change was recorded in |
| `input_event` | `state` | Name of the trial's open state, such as `response`, or `null` if none is open |

The device keeps the `trial_record` messages of the current or last session, and clears them when a session starts. `input_event` messages are not kept.

### On Connection

When a dashboard connects, the device sends:

1. Up to 200 recent `log` messages
2. `device_info`, `session_state`, every kept `trial_record`, and `input_state`, on the next frame

The second group goes to every connected dashboard. Dashboards that are already connected receive the `trial_record` messages again and de-duplicate by `trialNum`. `input_event` messages are not replayed.

## Protocol Files

A protocol file is a JSON object describing a session: one stage, run as a training trial followed by an inter-trial interval, repeated until the session duration has passed. The dashboard creates and validates these files and sends the whole object to the device in `session_start`. Validation rules are in [Protocols](../docs/protocols.md), and the trial's behavior in [Sessions and Trials](../docs/sessions-and-trials.md#stage-trial). See [protocols/example.json](protocols/example.json).

| Field | Description |
| --- | --- |
| `format` | Always `"bbox-protocol"`. |
| `format_version` | Always `2` |
| `metadata` | `name` (required), `description`, `author`, `created_at`, `modified_at`, and `dashboard_version`. Only `name` is used by the device. |
| `session_duration_min` | Session length in minutes, a positive integer |
| `stage` | The stage. See below. |

Durations are whole milliseconds. A limit of 0 is unlimited.

### Stage

| Field | Description |
| --- | --- |
| `stimulus` | `none`, `vertical_only` (vertical bars on a random display, the other blank; correct lever same side), or `vertical_and_horizontal` (four equally likely cases: vertical bars on a random display with correct lever same side, or horizontal bars on a random display with correct lever opposite side; requires `correct_lever`). |
| `response.accept` | `none` (the reward at stimulus onset, a lick is the response), `any_lever`, or `correct_lever` (the lever on the stimulus side, requires a stimulus) |
| `response.response_window_ms` | Time allowed for a lever press, a limit. Unused when `accept` is `none`. |
| `response.lever_lights`, `response.port_light` | Outputs on during the response phase. Unused when `accept` is `none`. |
| `response.bias_correction.enabled` | If `true`, a lever bias is followed by a training trial that rewards only the opposite lever. Requires `accept` `any_lever`. See [Bias Correction](../docs/sessions-and-trials.md#bias-correction). |
| `response.bias_correction.max_presses` | The number of presses of one lever, from the start of a training trial to the end of its interval, at which the next trial is corrected. At least 1. |
| `reward.valve_time_ms` | Reward valve time: how long the water valve opens for a reward, at least 1 |
| `reward.retrieval_ms` | Time allowed to lick after the reward, a limit |
| `reward.keep_stimulus` | If `true`, the stimulus stays on until reward retrieval ends. Otherwise it clears at the response. No effect when `accept` is `none` or without a stimulus. |
| `reward.lever_lights`, `reward.port_light` | Outputs on during reward retrieval |
| `error_timeout.enabled` | If `true`, an error is followed by the error timeout |
| `error_timeout.duration_ms` | Length of the error timeout, positive when `enabled` |
| `inter_trial_interval_ms` | Length of the interval trial after each training trial |

All fields are required. The training stages are presets in `STAGE_PRESETS` in `dashboard/src/lib/protocol.ts`.
