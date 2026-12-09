# Dashboard

The dashboard is an Electron desktop application for running behavior box devices. It connects to devices over the network to run sessions, test hardware, create and edit task protocols, view device logs, and copy session data.

## Status

Version 1.4.0. Current limitations:

* The protocol editor offers training stages 1 to 6, but the device only implements stage 1. A session using any other stage is rejected by the device when it starts.
* The editor does not edit the protocol's description and author. These can be set by editing the JSON file, and the editor keeps them when saving.
* Connections to devices are unencrypted and unauthenticated (`ws://`).
* The subject, loaded protocol, and console of each device tab are not saved between launches.

## Installation

Installers for macOS and Windows are attached to each [release](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/releases). They are not code-signed. See [docs/setup-and-operation.md](../docs/setup-and-operation.md#4-install-the-dashboard) for how to open them on each platform.

## Development

```bash
yarn install
yarn vite:dev       # terminal 1: interface development server
yarn electron:dev   # terminal 2: dashboard window
```

The interface reloads when files in `src/` change. Changes to `main.js` or `preload.js` require restarting `yarn electron:dev`. All scripts and packaging are described in [docs/building-and-releasing.md](../docs/building-and-releasing.md#dashboard).

## Using the Dashboard

The left side of the window lists devices and shows information about the selected device. The right side has a tab for each device.

### Devices

Click *Add Device* and enter a name, IP address, and port. The device's address is shown on its displays. A device running on the same computer uses `localhost` and port `8765`. Two devices cannot have the same address and port. Devices are saved in `devices.json` in the devices directory (see [Settings](#settings)) and are loaded at startup.

Click *Select* on a device in the list to show its information and tab. Click *Edit* to change or remove a device. A device must be disconnected to edit it.

### Connecting

Select a device and click *Connect* under *Device Information*. The icon on the device's tab shows its state:

| Icon | State |
| --- | --- |
| Red | Disconnected |
| Pulsing orange | Connecting |
| Green | Connected |
| Pulsing green | Running a session |

While connected, *Device Information* shows the device's software version, platform, hostname, operating system, start time, and free storage.

### Device Tab

| Section | Description |
| --- | --- |
| Session controls | Subject, protocol, and *Display Settings*, *Start Session*, and *Stop Session* buttons. *Display Settings* opens the grating size, brightness, and border for each display, with the sizes they give. They are saved with the device, and read-only while a session runs. See [Stimuli](../docs/stimuli.md#display-settings). |
| Input Status | Live state of each lever, light, nose poke, and the water valve |
| Test Status | Hardware tests. Output tests run for the duration entered next to them. Input tests pass when the input is triggered within 10 seconds. A test's button is disabled while that test is running. |
| Session Statistics | Trial counts, presses, nose pokes, and rewards for the current session, the active trial, elapsed times, and the session's folder on the device |
| Console | Log messages from the device, colored by level: green for `success`, orange for `warning`, red for `error` and `critical`. Recent messages are sent when the dashboard connects. |

### Running a Session

1. Enter the subject.
2. Click *Choose a protocol file...*, select a protocol, review it, and click *Confirm*. The file picker starts in the protocol directory.
3. Click *Start Session*.

The session runs until the protocol's timeline finishes or *Stop Session* is clicked. If the timeline is set to loop, it runs until stopped. The device records the session to its own storage as it runs.

### Protocols

Click *New Protocol* to create a protocol, or *Edit Protocol* to change the loaded one. In the editor:

* Click *Add Trial* to add an interval or a training stage after the selected item.
* Select an item to change its description, repeat count, or interval duration, move it up or down, or remove it.
* Set the protocol's default parameters. They are disabled until the timeline has an item.
* Set a training item's parameter overrides. An empty field uses the protocol's value, shown as the placeholder. The ITI parameters cannot be overridden.
* A warning icon on a timeline item and a message under the field mark a cue or hold override, or an interval duration, outside the protocol's range. The protocol can still be saved and loaded.
* Check *Loop Protocol Timeline* to restart the timeline when it ends.

Click *Save* to write the protocol to a JSON file. A new protocol is saved in the protocol directory by default. The protocol is checked before saving, and any problems are listed in the editor. The file format is described in [shared/README.md](../shared/README.md#protocol-files).

### Syncing Data

Click *Sync Data* while connected. The device sends every file in its data folder that is not already in the data directory, and the files are written to the same paths under it, for example `<data directory>/Subjects/<subject>/<date>/<NNN>/`. Existing files are never overwritten, and the device keeps its own copies. Files from a session that is still running are skipped until it ends.

### Settings

Click *Settings*, next to *Add Device*, to choose where the dashboard stores files. Click *Choose...* to pick a folder, then *Save*. *Reset to Defaults* restores the default folders.

| Setting | Description | Default |
| --- | --- | --- |
| Data Directory | Where *Sync Data* writes device data | `Documents/Behavior Box/Data` |
| Protocol Directory | Where protocol files are opened from and saved to | `Documents/Behavior Box/Protocols` |
| Devices Directory | Where `devices.json` is stored | The application's user data folder |

When the devices directory changes, the current `devices.json` is copied to the new directory and the old copy is left in place. If the new directory already has a `devices.json`, that device list is loaded instead. The devices directory can only be changed while every device is disconnected.

Settings are saved in `settings.json` in the application's user data folder. A setting missing from the file uses its default. A `settings.json` or `devices.json` that is not valid JSON or fails validation is renamed with an `.invalid-<timestamp>` suffix, and the defaults are used.

## Troubleshooting

| Symptom | Cause |
| --- | --- |
| *Connection Failed* notification | The device is not running, or is not reachable at the address and port entered. On the Pi, the dashboard computer must be on the device's Wi-Fi network. |
| *Start Session* is disabled | The device is not connected, no protocol is loaded, the subject is empty, or a session is already running. |
| A session does not start | The device rejected it. The reason is in the *Console*, for example a training stage that is not implemented on the device. |
| *Edit* is disabled for a device | The device is connected. Disconnect it first. |
| The devices directory cannot be changed | A device is connected. Disconnect every device first. |
| *Sync Data* reports *Device stopped responding during sync* | No file arrived from the device for 30 seconds. Files already written are kept, and running *Sync Data* again copies the rest. |
| *Could not load settings* or *Could not load devices* at startup | The file was invalid. It has been renamed with an `.invalid-<timestamp>` suffix in the same folder and can be recovered by hand. |

## Source Layout

```text
dashboard/
├── main.js                  Electron main process: device connections, data sync, settings, file access
├── preload.js               The `window.dashboardAPI` bridge between the main process and the interface
├── types/index.d.ts         Shared TypeScript types, including `DashboardAPI`
└── src/
    ├── App.tsx              Device list, device information, and device tabs
    ├── components/          Interface components, one folder each
    └── lib/
        ├── display.ts       Display settings defaults, validation, and display sizes
        ├── protocol.ts      Protocol defaults, validation, and serialization
        └── util.ts          Shared helpers
```

The main process holds one WebSocket connection per connected device. Messages from devices are validated in `main.js` and forwarded to the interface over IPC channels. The interface sends commands back through `window.dashboardAPI`.

The interface uses React with [Blueprint](https://blueprintjs.com/) components. Protocol files and device messages are validated with [Zod](https://zod.dev/).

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

Add the command to `TEST_COMMANDS` in [shared/commands.json](../shared/commands.json), add a row to `TESTS` in `src/components/DeviceTab/index.tsx`, and implement the test on the device in `TestRunner::start()`.

### Adding a Protocol Parameter or Timeline Item Type

Protocol defaults, labels, and schemas are in `src/lib/protocol.ts`, and the matching types are in `types/index.d.ts`. The device reads the same fields, so both applications need updating. See [device/src/session/trials/README.md](../device/src/session/trials/README.md#adding-a-trial-type).

### Version

Update `version` in `package.json` for each release. It is saved as `dashboard_version` in each protocol file the dashboard writes, and must match the release tag and the device version.

## Documentation

| Document | Contents |
| --- | --- |
| [docs/setup-and-operation.md](../docs/setup-and-operation.md) | Setting up a behavior box and connecting the dashboard |
| [docs/building-and-releasing.md](../docs/building-and-releasing.md) | Building and packaging the dashboard |
| [docs/dashboard-architecture.md](../docs/dashboard-architecture.md) | Process structure, IPC channels, interface components, stored files |
| [docs/protocols.md](../docs/protocols.md) | Protocol loading, validation, editing, and saving |
| [docs/data.md](../docs/data.md) | Session data files and data sync |
| [shared/README.md](../shared/README.md) | WebSocket messages and the protocol file format |

## License

Licensed under the [Creative Commons Attribution-NonCommercial-ShareAlike 4.0 International License](http://creativecommons.org/licenses/by-nc-sa/4.0/), as described in the [top-level README](../README.md#license).
