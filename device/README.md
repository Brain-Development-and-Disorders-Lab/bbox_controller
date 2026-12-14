# Device

The device application runs on the behavior box. It reads the levers and nose poke, drives the lights, water valve, and stimulus displays, runs sessions sent from the dashboard, and records session data. On macOS it runs in simulation mode, with the keyboard standing in for the box's inputs.

## Building

Build commands, dependencies, and platforms are in [Building and Releasing](../docs/building-and-releasing.md#device). The Docker build environments are in [docker/](docker/).

## Running

```bash
./behavior_box_device [port]
```

Run it from the folder containing the executable and `assets/`: `dist/mac/` or `dist/pi/` after building, or the extracted release folder. `port` defaults to `8765`. An invalid port, or more than one argument, exits with code 1. Press `Esc` to quit, or send the process `SIGINT`, `SIGTERM`, or `SIGHUP` (see [Safety](../docs/device.md#safety)).

Using the device is described in [Installation](../docs/installation.md) and [Device](../docs/device.md), including simulation mode and troubleshooting.

## Source Layout

```text
src/
├── main.cpp                Logging setup and command-line arguments
├── application.{h,cpp}     Main loop, dashboard commands, and messages to dashboards
├── version.h               Device software version and commit
├── platform.h              Whether the build simulates the hardware
├── timing.{h,cpp}          The clock used for every recorded time, replaced in the unit tests
├── diagnostics/            Hardware tests requested from the dashboard
├── display/                Stimulus display windows, gratings, and text rendering
├── hardware/               GPIO interface, input debounce, output pulses, pin numbers, simulated and Pi backends
├── network/                WebSocket server, log forwarding, and the hostname and IP address
├── session/                Protocol parsing, session running, data recording
│   └── trials/             Trial implementations
├── simulation/             Simulator: key bindings, simulation banner, and status panel
└── storage/                Data root, and data sync to the dashboard
tests/                      Unit tests (doctest)
└── support/                Stopped clock, fake GPIO backend, session harness, temporary folders
```

The main loop and threads are described in [Architecture](../docs/device.md#architecture).

## Extending the Device

### Trials

The stage run by training trials is defined in protocol files. Stage settings and trial types are implemented in `src/session/trials/`. See [src/session/trials/README.md](src/session/trials/README.md).

### Dashboard Commands

Commands from the dashboard are handled in `Application::handleMessage()` in [src/application.cpp](src/application.cpp). To add a command:

1. Add a branch for the command name in `handleMessage()`.
2. Add the command name to [shared/commands.json](../shared/commands.json).
3. Document the command and any reply in [shared/README.md](../shared/README.md).

Hardware tests are added to `kTests` in [src/diagnostics/test_runner.cpp](src/diagnostics/test_runner.cpp), with the outputs to switch on or the inputs to wait for, and to `TEST_COMMANDS` in [shared/commands.json](../shared/commands.json). Test behavior is described in [shared/README.md](../shared/README.md#dashboard-to-device).

### Messages to the Dashboard

Use `server_.broadcast()` with a JSON object containing a `type` field. The dashboard ignores unknown message types. Receiving a new type requires a dashboard change (see [Adding a Device Message](../dashboard/README.md#adding-a-device-message)).

### Inputs and Outputs

Inputs and outputs are listed in [src/hardware/channels.h](src/hardware/channels.h). To add a channel:

1. Add it to the `Input` or `Output` enum, increase `kInputCount` or `kOutputCount`, and add its message name to `kInputNames` or `kOutputNames`.
2. Add its pin and polarity to `kInputs` or `kOutputs` in [src/hardware/pins.h](src/hardware/pins.h), at the same position as in the enum.
3. Add a row to `kControls` in [src/simulation/controls.h](src/simulation/controls.h) for the simulation panel, with a key if the channel is controllable.
4. Add the name to `InputChannel` and `INPUT_CHANNELS` in the dashboard, for display in *Input Status*.

### Stimuli

Trials show gratings with `TrialContext::showGrating()`. See [Gratings](../docs/device.md#gratings).

### Version

See [Versions](../docs/building-and-releasing.md#versions).

## Documentation

See the [documentation index](../docs/README.md).

## License

Licensed under the [Creative Commons Attribution-NonCommercial-ShareAlike 4.0 International License](http://creativecommons.org/licenses/by-nc-sa/4.0/), as described in the [top-level README](../README.md#license). IXWebSocket, spdlog, nlohmann/json, and doctest in `third_party/` and the IBM Plex fonts in `assets/fonts/` are distributed under their own licenses, included alongside them. Release packages include the third-party licenses in `licenses/`.
