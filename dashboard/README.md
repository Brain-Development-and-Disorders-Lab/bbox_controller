# Dashboard

The dashboard is an Electron desktop application for running behavior box devices. It connects to devices over the network to run sessions, test hardware, edit protocols, view device logs and session statistics, and copy session data. Connections to devices are unencrypted and unauthenticated (`ws://`).

Installers for macOS and Windows are attached to each [release](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/releases). They are not code-signed. See [Install the Dashboard](../docs/setup-and-operation.md#4-install-the-dashboard). Development commands are in [Building and Releasing](../docs/building-and-releasing.md#dashboard).

## Using the Dashboard

The left side of the window lists devices and shows information about the selected device. The right side has a tab for each device. [Dashboard Workflows](../docs/dashboard-workflows.md) describes adding a device, configuring the displays, and creating a stage, with screenshots.

### Devices

Click *Add Device* to add a device (see [Adding a Device](../docs/dashboard-workflows.md#adding-a-device)). Devices are saved and loaded at startup. Click *Select* on a device to show its information and tab, and *Edit* to change or remove it while it is disconnected.

### Connecting

Select a device and click *Connect* under *Device Information*. The icon on the device's tab shows its state:

| Icon | State |
| --- | --- |
| Red | Disconnected |
| Pulsing orange | Connecting |
| Green | Connected |
| Pulsing green | Running a session |

While connected, *Device Information* shows the software version, platform (*Simulated* or *Raspberry Pi*), hostname, operating system, start time, and free storage. These are cleared on disconnect.

On connecting, the device sends its recent log lines and the state and trial records of its current or last session. A dashboard that connects or reconnects during a session shows its progress, console, and plots.

The dashboard's version is shown at the bottom of the device list. When a newer release is on GitHub, *Update Available* is shown beside it, and clicking it opens the release page. Update the dashboard and devices together. See [Versions](../docs/dashboard-architecture.md#versions).

### Device Tab

| Section | Description |
| --- | --- |
| Session controls | Subject, protocol, and the *Display Settings*, *Start Session*, and *Stop Session* buttons. *Display Settings* sets the grating size, brightness, and border for each display (see [Configuring the Displays](../docs/dashboard-workflows.md#configuring-the-displays)). *Start Session* is enabled when the device is connected and runs the same version as the dashboard, a protocol is loaded, a subject is entered, the display settings are valid, and no session is running. *Stop Session* is enabled while a session runs. |
| Input Status | Live state of each lever, light, nose poke, and the water valve |
| Test Status | One row per hardware test, with a duration of 1 to 10,000 ms for output tests. Indicators are blue before the first run, orange while running, green for passed, and red for failed. *Test Displays* is disabled while the display settings are invalid. How to run the tests is in [Check the Hardware](../docs/setup-and-operation.md#7-check-the-hardware). |
| Session Statistics | The number of trials, the active trial, trial and session times, and the session's folder on the device. *Statistics* opens the session's plots (see [Statistics Plots](../docs/statistics-plots.md)) and is enabled once the device has reported a session. |
| Console | The last 1000 device log lines, colored by level: green for `success`, orange for `warning`, red for `error` and `critical`. Recent messages are sent when the dashboard connects. It is cleared when a new connection starts. |

The subject and loaded protocol are not saved between launches.

### Running a Session

The steps are in [Run a Session](../docs/setup-and-operation.md#8-run-a-session). The session repeats the protocol's stage, each trial followed by the inter-trial interval, and the device records each trial to its own storage as it finishes.

### How a Session Ends

| Cause | Recorded end state |
| --- | --- |
| The session duration passes | `completed` |
| *Stop Session* is clicked | `stopped` |
| `Esc` is pressed on the Pi, or the device is quit from its terminal | `stopped` |
| A trial fails with an error. The error is shown in the *Console*. | `stopped` |
| The device cannot write a trial, for example when its storage is full. The error is shown in the *Console*. | `stopped` |

The session's files are closed and the end state is recorded as `SESSION_END_STATE` (see [Task Settings](../docs/data.md#task-settings)). The trial in progress is saved and marked as interrupted, except when the device cannot write a trial: that trial is lost, and the trials before it are kept.

* If the dashboard disconnects, the session continues on the device. Reconnect to see its progress.
* If the Pi loses power or the device crashes, the trial in progress is lost and earlier trials are kept. Outputs, including the water valve, can stay on until the device is started again or the Pi is powered off.

### Protocols

Click *New Protocol* to create a protocol, or *Edit Protocol* to change the loaded one. Each setting in the editor is described in [Creating a Stage](../docs/dashboard-workflows.md#creating-a-stage). Protocol checks, editor behavior, and saving are in [Protocols](../docs/protocols.md). The file format is in [shared/README.md](../shared/README.md#protocol-files).

*Save* writes the protocol to a JSON file, by default in the protocol directory. Problems are listed in the editor.

### Syncing Data

Click *Sync Data* while connected. Files not already in the data directory are copied to the same paths under it. A dialog shows the progress of each session and a summary, and *Open Folder* opens the data directory. See [Data Sync](../docs/data.md#data-sync).

### Settings

Click *Settings*, next to *Add Device*, to choose where the dashboard stores files. Click *Choose...* to pick a folder, then *Save*. *Reset to Defaults* restores the default folders.

| Setting | Description | Default |
| --- | --- | --- |
| Data Directory | Where *Sync Data* writes device data | `Documents/Behavior Box/Data` |
| Protocol Directory | Where protocol files are opened from and saved to | `Documents/Behavior Box/Protocols` |
| Devices Directory | Where `devices.json` is stored | The application's user data folder |

The devices directory can be changed only while every device is disconnected. The stored files are described in [Stored Files](../docs/dashboard-architecture.md#stored-files).

### Notifications

| Notification or console line | Meaning |
| --- | --- |
| *Successfully connected!* | The connection to the device opened. |
| *Connection Error: ...* | The connection failed or was lost. See [Troubleshooting](#troubleshooting). |
| *Could not load devices: ...* or *Could not load settings, using defaults: ...* | The file could not be read at startup. See [Troubleshooting](#troubleshooting). |
| *Could not save devices: ...* | The device list could not be written to the devices directory. Check the folder in [Settings](#settings). |
| *Could not save plot: ...* | The plot image could not be written to the chosen location. |
| `----- Connected at <time> -----` in the *Console* | The connection opened. The device also sends its recent log history when it connects. |
| `----- Disconnected at <time> -----` or `----- Connection failed at <time> -----` in the *Console* | The connection closed, or did not open. |

## Troubleshooting

| Symptom | Cause |
| --- | --- |
| *Connection Error* notification | The device is not running, or is not reachable at the address and port entered. The dashboard computer must be on the lab router's network. |
| *Start Session* is disabled | A condition listed under [Device Tab](#device-tab) is not met. |
| *Version Mismatch* under *Device Information* | The device and dashboard are different versions. Install the same release on both, see [Versions](../docs/building-and-releasing.md#versions). |
| A session does not start | The device rejected it. The reason is in the *Console*. |
| *Edit* is disabled for a device | The device is connected. Disconnect it first. |
| The devices directory cannot be changed | A device is connected. Disconnect every device first. |
| The sync dialog shows *Device stopped responding during sync* | No message arrived from the device for 30 seconds. Files already written are kept, and running *Sync Data* again copies the rest. |
| The sync dialog shows *Files were not written to the data directory in time* | The files were not written within 30 seconds of the device finishing. Files already written are kept, and running *Sync Data* again copies the rest. |
| The sync dialog warns that a session is still being recorded | The device does not send the files of the session being recorded. Run *Sync Data* again once it ends. |
| *Could not load settings* or *Could not load devices* at startup | The file was invalid. It was renamed with an `.invalid-<timestamp>` suffix in the same folder. |

## Source Layout

```text
dashboard/
├── main.js                  Electron main process: device connections, data sync, settings, file access
├── preload.js               The `window.dashboardAPI` bridge between the main process and the interface
├── types/index.d.ts         Shared TypeScript types, including `DashboardAPI`
├── tests/                   Tests run with `yarn test`, using Node's built-in test runner
└── src/
    ├── App.tsx              Device list, device information, and device tabs
    ├── components/          Interface components, one folder each
    └── lib/
        ├── dataSync.ts      Grouping of data sync progress by session
        ├── display.ts       Display settings defaults, validation, and display sizes
        ├── protocol.ts      Protocol format, stage presets, validation, and serialization
        ├── stageSummary.ts  The read-only summary of a stage's settings
        ├── statistics.ts    Measures for the statistics plots
        └── util.ts          Shared helpers, including toasts and number input parsing
```

The interface uses React with [Blueprint](https://blueprintjs.com/) components. Protocol files and device messages are validated with [Zod](https://zod.dev/). Processes and IPC are described in [Dashboard Architecture](../docs/dashboard-architecture.md#processes).

## Extending the Dashboard

### Adding a Device Message

To receive a new message type from the device:

1. In `main.js`, add a schema for the message to `DeviceMessageSchema` and a handler to `deviceMessageHandlers`. The handler forwards the message to the interface with `notifyDashboard("<channel>", payload)`.
2. In `preload.js`, add a subscription function, for example `onDeviceExample: (callback) => subscribe("device-example", callback)`.
3. In `types/index.d.ts`, add the payload type and the function to `DashboardAPI`.
4. In a component, subscribe in a `useEffect` and return the unsubscribe function it gives back.
5. Document the message in [shared/README.md](../shared/README.md).

Messages with an unknown `type` are logged and ignored. Messages that fail their schema are logged with the reason and ignored.

### Adding a Device Command

Commands are sent with `window.dashboardAPI.deviceCommand(device, { command: "<name>", ... })`. Add the command to `DeviceCommand` in `types/index.d.ts`, to [shared/commands.json](../shared/commands.json), and to [shared/README.md](../shared/README.md). The device must also handle it (see [device/README.md](../device/README.md#dashboard-commands)).

### Adding a Hardware Test

Add the command to `TEST_COMMANDS` in [shared/commands.json](../shared/commands.json), add a row to `TESTS` in `src/components/DeviceTab/index.tsx`, and add the test to `kTests` on the device (see [Dashboard Commands](../device/README.md#dashboard-commands)).

### Adding a Stage Setting

Stage presets, option labels, setting labels (`LABELS`), and schemas are in `src/lib/protocol.ts`, the matching types in `types/index.d.ts`, and the form in `src/components/ProtocolEditDialog`. Add the setting to every preset, give it a label in `LABELS`, and add it to `stageSummary()` in `src/lib/stageSummary.ts` for the load dialog. The device reads the same fields, and both applications need updating. See [Adding a Stage Setting](../device/src/session/trials/README.md#adding-a-stage-setting).

### Version

See [Versions](../docs/building-and-releasing.md#versions).

## Documentation

See the [documentation index](../docs/README.md).

## License

Licensed under the [Creative Commons Attribution-NonCommercial-ShareAlike 4.0 International License](http://creativecommons.org/licenses/by-nc-sa/4.0/), as described in the [top-level README](../README.md#license).
