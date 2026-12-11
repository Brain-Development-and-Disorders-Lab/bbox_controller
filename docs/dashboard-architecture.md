# Dashboard Architecture

The dashboard application in `dashboard/`. Both applications and their connection are in [Architecture](architecture.md). Usage and extension points are in [dashboard/README.md](../dashboard/README.md), protocol handling in [Protocols](protocols.md), data sync in [Data](data.md#data-sync), and building in [Building and Releasing](building-and-releasing.md).

## Processes

| File | Process | Responsibility |
| --- | --- | --- |
| `main.js` | Electron main | WebSocket connections, message validation, data sync, file dialogs, settings and device list storage, the latest release check |
| `preload.js` | Preload | Exposes `window.dashboardAPI` through `contextBridge` |
| `src/` | Renderer | React UI with Blueprint components |

The window uses `contextIsolation: true` and `nodeIntegration: false`. In development (`NODE_ENV=development`) it loads `http://localhost:5173` with developer tools open. Otherwise it loads `dist/index.html`.

### IPC

Commands from the renderer use `ipcRenderer.send` (connect, disconnect, device commands) or `ipcRenderer.invoke` (data sync, file dialogs, settings, device list). Device events reach the renderer on these channels, each exposed as a subscription function that returns an unsubscribe function:

| Channel | Source |
| --- | --- |
| `device-update` | Connection opened, closed, or failed |
| `device-info` | `device_info` |
| `device-log` | `log` |
| `device-test-state` | `test_state` |
| `device-input-state` | `input_state` |
| `device-session-state` | `session_state`, with `received_at` added on arrival |
| `device-data-sync-progress` | `data_sync_started`, as `started` with the data directory, and each `data_file` once written, as `file` with its status (`written`, `skipped`, or `failed`). Only for a sync this dashboard requested. |
| `device-trial-record` | `trial_record`, with `states`, `events`, and the trials table columns used by the statistics plots (`trialNum`, `trialType`, `intervals_0`, `intervals_1`, `response_times`, `feedbackType`, `choice`, `stimSide`, `rewardValveTime`, `interrupted`) |

`main.js` ignores `input_event` messages, which the dashboard does not use. Of the `session_state` statistics, only `n_trials` is checked and forwarded. An `input_state` message with an unknown channel, or a `session_state` whose `session_path` is not `Subjects/<subject>/<date>/<number>` or empty, is dropped.

`dataDirectoryOpen` opens the data directory setting in the file manager. The path is read by the main process, not passed from the renderer.

`updateCheck` requests the latest release from GitHub, and `releasePageOpen` opens its page (see [Versions](#versions)).

`plotSave` shows a save dialog for a plot image and writes the PNG. The dialog starts in the session's folder under the data directory. The folder is not created.

The full API is typed as `DashboardAPI` in `types/index.d.ts`.

## Interface

| Component | Function |
| --- | --- |
| `App.tsx` | Device list, *Device Information* panel, Connect/Disconnect/Sync Data buttons, one tab per device. Holds all device state. |
| `DeviceEditDialog` | Add, edit, or remove a device |
| `DisplaySettingsDialog` | Edit a device's [display settings](stimuli.md#display-settings) |
| `SettingsDialog` | Data, protocol, and devices directories |
| `DataSyncDialog` | Starts a data sync and shows its progress by session, the data directory, and a summary. Sessions are grouped in `src/lib/dataSync.ts`. See [Sync Dialog](data.md#sync-dialog). |
| `DeviceTab` | Session controls, Input Status, Test Status, Session Statistics, and Console for one device. Holds the current session's trial records. |
| `StatisticsDialog` | The eight session plots, drawn with Chart.js. Measures are computed in `src/lib/statistics.ts`. |
| `ProtocolLoadDialog` | Read-only review of a protocol file before it is loaded |
| `ProtocolEditDialog` | Create or edit a protocol |
| `StageSummary`, `StimulusPreview`, `DurationInput` | The read-only stage view in the load dialog, the possible-trials preview shared by both protocol dialogs, and the duration field with *Unlimited* in the editor |
| `UpdateStatus` | The dashboard's version at the bottom of the device list, and *Update Available* when a newer release exists. Clicking it opens the release page. |
| `StatusIndicator`, `ErrorCallout`, `EmptyState`, `LabeledRow`, `DialogActions` | Shared display components. `LabeledRow` is a bold label and its value. `DialogActions` is a dialog's Cancel and confirm buttons. |

## Versions

The dashboard's version and commit are in `src/lib/version.ts`. The commit is set at build time and is not shown, see [Commit](building-and-releasing.md#commit).

### Version Match

The device reports its version in `device_info`. When it differs from the dashboard's version, *Device Information* shows *Version Mismatch*, and *Start Session* is disabled with both versions in its tooltip. *Start Session* is also disabled until `device_info` arrives. The device checks `dashboard_version` in `session_start` as well (see [Sessions and Trials](sessions-and-trials.md#session-lifecycle)).

### Latest Release

`main.js` requests `https://api.github.com/repos/Brain-Development-and-Disorders-Lab/bbox_controller/releases/latest` at startup and every 6 hours, and returns only the release's version, its `tag_name` without the leading `v`. `App.tsx` compares it with the dashboard's version using `semver`. GitHub's latest release excludes drafts and pre-releases. Requests have a 10 second timeout, and GitHub allows 60 an hour for each IP address.

When the release is newer:

* `UpdateStatus` shows *Update Available* with the release's version.
* For a connected device with the same version as the dashboard, *Device Information* shows *Update Available*. With a version mismatch, only the mismatch is shown.

A failed request is logged by the main process, and the previous result is kept. The dashboard and device work without the check.

## Devices

A device entry is an `id` (a random UUID), a `name`, `network.host` and `network.port`, and optional `displaySettings`. Connection status and device information are runtime state and are not stored.

* `network.host` is a hostname, such as `bbox-1.local`, or an IPv4 address: dot-separated labels of letters, digits, and `-`, each 1 to 63 characters and not starting or ending with `-`. The port is 1 to 65535.
* Two entries cannot share an address and port. Addresses are compared ignoring case, and `localhost` and `127.0.0.1` are treated as the same.
* A device can be edited or removed only while disconnected.

### Connection

Status is `disconnected`, `connecting`, `connected`, or `disconnecting`. Connecting to a device that already has a socket closes the old socket first. Connection errors and successful connections are shown as notifications.

* A connection that does not open within 5 seconds fails.
* While connected, the dashboard pings the device every 5 seconds. A connection with no reply before the next ping is closed with the error *Device stopped responding*.
* *Disconnect* destroys the socket if the device has not completed the close within 5 seconds.

## Statistics

![The Statistics dialog, showing the Trial Outcomes, Trial Rate and Rewards, Lick Events, and Lever Press Events plots. The event plots shade each inter-trial interval grey.](../dashboard-statistics.png)

The *Statistics* dialog plots the session from the device's `trial_record` messages. The device sends raw data, and the dashboard computes every measure. Above the plots, it shows the number of training trials plotted, the number of rewarded trials and the total valve time requested for rewards, the number of latest trials shown in the event plots, and the session's state: a pulsing green icon and *Running* while the device is connected and running the session, or a red icon and *Stopped* otherwise.

* Training trials are plotted, sorted by trial number and numbered from 1. Interval trials appear only in the event plots and in the reward count.
* A trial is correct when `feedbackType` is 1. Every other training trial is an error, including one with no response and one interrupted by the session ending.
* Each training trial has one outcome: *Correct* (`feedbackType` 1), otherwise *Interrupted* (`interrupted`), otherwise *Wrong Choice* (`choice` −1 or 1), otherwise *No Response*.
* A trial is rewarded when its `rewardValveTime` is above 0.
* Reaction time is `response_times − intervals_0`, from trial onset to the response: a lever press, or with `accept` `none` the lick. Every trial has an onset, whatever the stage's settings. The stimulus is presented on the frame after trial onset, so with a stimulus this includes up to one display refresh. A trial without a response has no reaction time and is left out of the reaction time plots.
* Colors: grey for every trial, blue for a left stimulus, orange for a right stimulus (`stimSide`).

| Plot | Contents |
| --- | --- |
| Accuracy by Trial | Accuracy over every trial up to and including each trial: a grey line, with a dot per trial colored by stimulus side. A violet line shows accuracy over the latest 20 trials. |
| Averaged Accuracy | Accuracy over every trial, left-stimulus trials, and right-stimulus trials |
| Reaction Time by Trial | Each trial's reaction time. A grey line, with a dot per trial colored by stimulus side. |
| Averaged Reaction Time | Mean reaction time over every trial, left-stimulus trials, and right-stimulus trials |
| Trial Outcomes | The number of trials with each outcome, stacked, for every trial, left-stimulus trials, and right-stimulus trials |
| Trial Rate and Rewards | Against minutes from session start: training trials per minute over the last 5 minutes (or since session start, if shorter) at the end of each trial, and the running number of rewarded trials on the right axis |
| Lick Events | One row per trial, the earliest shown at the top. A black tick per `nose_poke_on`, in seconds from trial onset (a dashed line). |
| Lever Press Events | As *Lick Events*, with a blue tick per `left_lever_on` and an orange tick per `right_lever_on` |

The event plots show the latest 5, 10 (the default), or 20 trials, or all of them, chosen above the plots. Rows keep their trial numbers. A training trial's `reward_retrieval` state is shaded turquoise: it runs from water delivery until the next state is entered or the trial ends. A trial ends after the first lick or the retrieval limit, once the water valve has closed. The rewarded lick falls inside the shaded period. When the trial after a training trial is an interval, the interval's events are included in the training trial's row and the interval's time is shaded grey. Each shaded period has a legend entry when the shown trials include it. The plots run from 0.5 s before trial onset to the end of the longest trial shown, including its interval, or to at least 1 s. Every recorded event is plotted, with or without a stimulus. Trial axes show whole trial numbers only. The plots update as each trial record arrives.

The records are kept by `trialNum`, and a record replayed on connection replaces the record with the same `trialNum`. They are kept across reconnections and replaced when `session_state` reports a different, non-empty `session_path`. A device that restarted reports an empty path, and the last session's plots are kept.

Each plot's *Save Plot* button is always enabled and saves the plot as currently shown. The image is a PNG named `<subject>_<date>_<number>_<plot>.png`.

## Stored Files

| File | Location | Notes |
| --- | --- | --- |
| `settings.json` | Electron `userData` folder | `dataDirectory`, `protocolDirectory`, `devicesDirectory`, all absolute paths. Missing keys take their defaults. Re-read on every use. |
| `devices.json` | `devicesDirectory` | `{ "devices": [{ id, name, network: { host, port }, displaySettings }] }`. Without `displaySettings`, the defaults are used. |
| Protocol files | `protocolDirectory` by default | Any location can be chosen in the file dialogs |
| Synced data | `dataDirectory` | Same layout as the device's data root |

Defaults for the three directories are in [dashboard/README.md](../dashboard/README.md#settings).

* `settings.json` and `devices.json` are written to a `.tmp` file and then renamed into place.
* If either file fails to parse or validate, it is renamed with an `.invalid-<timestamp>` suffix and the defaults (or an empty device list) are used.
* Changing `devicesDirectory` is refused while any device is connected. Otherwise the current `devices.json` is copied to the new directory unless one already exists there, and the device list is reloaded from the new location. The old copy is left in place.
* *Reset to Defaults* restores the default directories, except `devicesDirectory` while it is locked.
* The protocol directory is created, if it does not exist, before the file dialog for opening or saving a protocol is shown.
