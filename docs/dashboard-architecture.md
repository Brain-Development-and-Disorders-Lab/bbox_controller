# Dashboard Architecture

The dashboard application in `dashboard/`. Both applications and their connection are in [Architecture](architecture.md). Usage and extension points are in [dashboard/README.md](../dashboard/README.md), protocol handling in [Protocols](protocols.md), data sync usage in [Data](data.md#data-sync), and building in [Building and Releasing](building-and-releasing.md).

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

The *Statistics* dialog plots the session from the device's `trial_record` messages. The device sends raw data, and the dashboard computes every measure in `src/lib/statistics.ts`. Each plot and its calculation is described in [Statistics Plots](statistics-plots.md).

The measures use these `trial_record` fields:

| Measure | Fields |
| --- | --- |
| Training trial | `trialType` `training`, sorted by `trialNum` |
| Correct | `feedbackType` 1 |
| Outcome | *Correct* (`feedbackType` 1), otherwise *Interrupted* (`interrupted`), otherwise *Wrong Choice* (`choice` −1 or 1), otherwise *No Response* |
| Rewarded | `rewardValveTime` above 0, in a trial of any type |
| Stimulus side | `stimSide` |
| Reaction time | `response_times − intervals_0`. Every trial has an onset, whatever the stage's settings. The stimulus is presented on the frame after trial onset, so with a stimulus this includes up to one display refresh. |
| Trial rate | `intervals_1` of each training trial |
| Event plots | `nose_poke_on`, `left_lever_on`, and `right_lever_on` in `events`, the `reward_retrieval` entries in `states`, and the interval trial numbered directly after each training trial |

The records are kept by `trialNum`, and a record replayed on connection replaces the record with the same `trialNum`. They are kept across reconnections and replaced when `session_state` reports a different, non-empty `session_path`. A device that restarted reports an empty path, and the last session's plots are kept.

## Data Sync

1. The dashboard lists every file under `<data directory>/Subjects/`, as paths relative to the data directory.
2. It sends `data_sync` with that list as `exclude`.
3. The device lists every file under its data root in sorted order and skips those named in `exclude` and those inside the session being recorded (logged as `[Storage] Skipping <folder> until its session ends`). It sends `data_sync_started` listing the remaining files and the skipped session, then sends the files from the main loop, one per frame, each as a `data_file` message containing the whole file as a string, then sends `data_sync_complete`. A `data_sync` received while one is in progress restarts it with the new `exclude` list.
4. The dashboard writes each file to the same relative path under its data directory, as `<file>.part` renamed to `<file>` once written. It rejects paths that resolve outside the data directory and never overwrites an existing file. A `.part` file left by an interrupted write is replaced by the next sync.
5. The dashboard shows the sync in a dialog (see [Sync Dialog](data.md#sync-dialog)).

* The dashboard abandons the sync if 30 seconds pass without a message from the device, if its files are not written within 30 seconds of `data_sync_complete`, or if the device disconnects. Files written after a sync is abandoned are kept but not reported.
* `data_sync_started`, `data_file`, and `data_sync_complete` messages go to every connected dashboard, which ignore ones they did not request.
* A file that cannot be read is logged and skipped. Bytes that are not valid UTF-8 are replaced with U+FFFD.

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
