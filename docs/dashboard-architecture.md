# Dashboard Architecture

The dashboard application in `dashboard/`. Protocol handling is covered in [Protocols](protocols.md) and data sync in [Data](data.md#data-sync). Build instructions are in [Building and Releasing](building-and-releasing.md), and usage and extension in [dashboard/README.md](../dashboard/README.md).

## Processes

| File | Process | Responsibility |
| --- | --- | --- |
| `main.js` | Electron main | WebSocket connections, message validation, data sync, file dialogs, settings and device list storage |
| `preload.js` | Preload | Exposes `window.dashboardAPI` through `contextBridge` |
| `src/` | Renderer | React UI with Blueprint components |

The window uses `contextIsolation: true` and `nodeIntegration: false`. In development (`NODE_ENV=development`) it loads `http://localhost:5173` with developer tools open. Otherwise it loads `dist/index.html`. The window title includes the dashboard version.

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

The full API is typed as `DashboardAPI` in `types/index.d.ts`.

## Interface

| Component | Function |
| --- | --- |
| `App.tsx` | Device list, *Device Information* panel, Connect/Disconnect/Sync Data buttons, one tab per device. Holds all device state. |
| `DeviceEditDialog` | Add, edit, or remove a device |
| `SettingsDialog` | Data, protocol, and devices directories |
| `DeviceTab` | Session controls, Input Status, Test Status, Session Statistics, and Console for one device |
| `ProtocolLoadDialog` | Read-only review of a protocol file before it is loaded |
| `ProtocolEditDialog` | Create or edit a protocol |
| `ProtocolTimeline`, `ProtocolParameterList` | Timeline and parameter views shared by both protocol dialogs. The timeline shows per-item warnings, and the parameter list shows per-parameter warnings, placeholders, and a disabled state. |
| `StatusIndicator`, `ErrorCallout`, `EmptyState` | Shared display components |

## Devices

A device entry is an `id` (a random UUID), a `name`, and `network.ip`/`network.port`.

* The address must be `localhost` or four dot-separated groups of 1–3 digits. The port must be 1–65535.
* Two entries cannot share an address and port. `localhost` and `127.0.0.1` are treated as the same.
* A device can only be edited or removed while disconnected.
* Runtime state (connection status, device info) is not stored.

### Connection

Connection status is `disconnected`, `connecting`, `connected`, or `disconnecting`. Connecting to a device that already has a socket closes the old socket first. Connection failures and successful connections are shown as notifications.

| Tab icon | State |
| --- | --- |
| Red | Disconnected |
| Pulsing orange | Connecting |
| Green | Connected |
| Pulsing green | Running a session |

While connected, *Device Information* shows the software version, platform (*Simulated* or *Raspberry Pi*), hostname, operating system, start time, and free storage. These are cleared on disconnect.

## Device Tab

* **Session controls.** *Start Session* requires a connected device, a loaded protocol, and a non-empty subject (trimmed before sending), and is disabled while a session runs. *Stop Session* is enabled only while a session runs. The subject field and loaded protocol are held in component state only and are not saved. A warning tag next to the loaded protocol shows its warning count (`protocolWarningCount()`) when it is above zero.
* **Input Status** shows the seven channels from `input_state`.
* **Test Status** has one row per test. Output tests have a duration field, which defaults to 1000 ms. Input tests send a `parameter` of 0. Only commands listed in `shared/commands.json` under `TEST_COMMANDS` are sent. Indicators show orange while running, green for passed, red for failed, and blue before the test has run. A test's button is disabled while that test is running.
* **Session Statistics** shows the six counters, the active trial (labelled from the loaded protocol, or by item ID if the loaded protocol does not contain it), trial and session times, and the session's folder on the device. The timers add the time since the last `session_state` to the device-reported elapsed times, and redraw every 250 ms while running.
* **Console** shows device log messages, up to 1000 lines, and marks connection changes. Each message is a line colored by level: green for `success`, orange for `warning`, red for `error` and `critical`, and white otherwise. It stays scrolled to the newest line unless scrolled up. It is cleared, along with the input, test, and session state, when a new connection starts.

## Stored Files

| File | Location | Notes |
| --- | --- | --- |
| `settings.json` | Electron `userData` folder | `dataDirectory`, `protocolDirectory`, `devicesDirectory`, all absolute paths. Missing keys take their defaults. Re-read on every use. |
| `devices.json` | `devicesDirectory` | `{ "devices": [{ id, name, network: { ip, port }, displaySettings }] }`. `displaySettings` is optional, the defaults are used when it is absent. |
| Protocol files | `protocolDirectory` by default | Any location can be chosen in the file dialogs |
| Synced data | `dataDirectory` | Same layout as the device's data root |

### Settings

| Setting | Default |
| --- | --- |
| `dataDirectory` | `Documents/Behavior Box/Data` |
| `protocolDirectory` | `Documents/Behavior Box/Protocols` |
| `devicesDirectory` | The `userData` folder |

* `settings.json` and `devices.json` are written to a `.tmp` file and then renamed into place.
* If either file fails to parse or validate, it is renamed with an `.invalid-<timestamp>` suffix and the defaults (or an empty device list) are used.
* Changing `devicesDirectory` is refused while any device is connected. Otherwise the current `devices.json` is copied to the new directory unless one already exists there, and the device list is reloaded from the new location. The old copy is left in place.
* *Reset to Defaults* restores the default directories, except `devicesDirectory` while it is locked.
* The protocol directory is created when a protocol dialog opens, if it does not exist.
