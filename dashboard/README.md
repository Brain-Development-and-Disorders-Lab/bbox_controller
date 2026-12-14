# Dashboard

The dashboard is an Electron desktop application for running behavior box devices. It connects to devices over the network to run sessions, test hardware, edit protocols, view device logs and session statistics, and copy session data. Connections to devices are unencrypted and unauthenticated (`ws://`).

Using the dashboard is described in the [documentation](../docs/README.md), starting with [Installation](../docs/installation.md#5-install-the-dashboard) and [Dashboard](../docs/dashboard.md). Development commands are in [Building and Releasing](../docs/building-and-releasing.md#dashboard).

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

The interface uses React with [Blueprint](https://blueprintjs.com/) components. Protocol files and device messages are validated with [Zod](https://zod.dev/). Processes and IPC are described in [Processes](../docs/dashboard.md#processes).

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
