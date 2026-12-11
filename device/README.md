# Device

The device application runs on the behavior box. It reads the levers and nose poke, drives the lights, water valve, and stimulus displays, runs sessions sent from the dashboard, and records session data. On macOS it runs in simulation mode, with the keyboard standing in for the box's inputs.

## Building

Build commands, dependencies, and platforms are in [Building and Releasing](../docs/building-and-releasing.md#device). The Docker build environments are in [docker/](docker/).

## Running

```bash
./behavior_box_device [port]
```

Run it from the folder containing the executable and `assets/`: `dist/mac/` or `dist/pi/` after building, or the extracted release folder.

| Option | Default | Description |
| --- | --- | --- |
| `port` | `8765` | Port the device listens on for dashboard connections, 1 to 65535. An invalid port, or more than one argument, exits with code 1. |

Log messages are printed to the terminal and sent to connected dashboards. Press `Esc` to quit, or send the process `SIGINT`, `SIGTERM`, or `SIGHUP`. Shutdown behavior is in [Device Architecture](../docs/device-architecture.md#safety). Installation on a Raspberry Pi 5, including wiring, is in [Setup and Operation](../docs/setup-and-operation.md).

### Simulation Mode

On macOS two windows stand in for the box's displays: *Behavior Box - Display 1 (L)* is the left display, and *Behavior Box - Display 2 (R)* is the right display. An orange banner marks simulation mode, and a panel on the left display shows the state of each input and output. Closing either window quits the application.

![The left simulated display, showing the simulation banner, the input status panel with each channel's key, and the dashboard connection message with the device's address](device.png)

Hold a key to activate the matching input or output. Simulated inputs are [debounced](../docs/device-architecture.md#input-debounce) like the box's:

| Key | Channel |
| --- | --- |
| `1` | Left lever |
| `2` | Right lever |
| `Space` | Nose poke |
| `J` | Left lever light |
| `L` | Right lever light |
| `K` | Nose light |

The water valve has no key. It is shown in the panel when a trial or test opens it.

To run a macOS release build instead of building, install SDL with `brew install sdl3 sdl3_ttf`, extract `bbox-device-<version>-mac-arm64.tar.gz`, and run `./behavior_box_device` from the extracted folder.

## Troubleshooting

Messages appear in the terminal and in the dashboard's *Console*. Pi setup problems (GPIO access, libraries, network) are in [docs/setup-and-operation.md](../docs/setup-and-operation.md#problems).

| Message | Cause and fix |
| --- | --- |
| `[Networking] Failed to listen` | The port is in use, for example by another copy of the device. Stop it or choose another port. |
| `[Display] Failed to load font` | `assets/fonts/` is not next to the executable. Run the executable from the build or release folder. |
| `[GPIO] <input> lost N edge(s), the kernel's event buffer overflowed` | Presses or releases on that input are missing from the record. Check the input's wiring and grounding. |
| `[GPIO] Unable to read input edges`, `[GPIO] Unable to switch ... on` or `off` | Reading or setting a GPIO line failed. Only the first failure is logged. Stop the session, restart the device, and check the water valve and lights by hand. |
| `[Session] The water valve did not open in trial N` | Setting the valve's GPIO line failed. The reward is not counted and no valve time is recorded. Check the valve by hand with *Test Water Delivery*. |
| `[Display] Failed to read the size of display N` | SDL could not report the display's size. That display is not used. Check its cable and restart the device. |
| `[Storage] Unable to record trial N` | A trial could not be written, for example when the disk is full. The session stops and trials already written are kept. Free space. |
| `[Storage] Unable to create`, `Unable to write session files`, or `Unable to write` a settings file | The data folder `~/bbox_data` cannot be written. Check permissions and free space. |
| `[Networking] Invalid message for command "..."` | A message had a missing or mistyped field, `session_start` carried an invalid protocol, `session_start` or `test_displays` carried invalid display settings, or `session_start` came from a dashboard with a different version. The message is dropped. The reason follows the command name. |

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

The main loop and threads are described in [Device Architecture](../docs/device-architecture.md).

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

Trials show gratings with `TrialContext::showGrating()`. See [Stimuli](../docs/stimuli.md).

### Version

See [Versions](../docs/building-and-releasing.md#versions).

## Documentation

See the [documentation index](../docs/README.md).

## License

Licensed under the [Creative Commons Attribution-NonCommercial-ShareAlike 4.0 International License](http://creativecommons.org/licenses/by-nc-sa/4.0/), as described in the [top-level README](../README.md#license). IXWebSocket, spdlog, nlohmann/json, and doctest in `third_party/` and the IBM Plex fonts in `assets/fonts/` are distributed under their own licenses, included alongside them. Release packages include the third-party licenses in `licenses/`.
