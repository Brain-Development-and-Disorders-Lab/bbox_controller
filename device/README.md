# Device

The device application runs on the behavior box. It reads the levers and nose poke, drives the lights, water valve, and stimulus displays, runs sessions sent from the dashboard, and records session data. On macOS it runs in simulation mode, with the keyboard standing in for the box's inputs.

Limitations are listed in [Sessions and Trials](../docs/sessions-and-trials.md#implemented-trials) and [System Architecture](../docs/system-architecture.md#limitations).

## Building

```bash
make mac           # macOS, simulation mode
make pi            # Raspberry Pi 5, run on the Pi
make pi-trixie     # Raspberry Pi OS Trixie, in Docker on another computer
make pi-bookworm   # Raspberry Pi OS Bookworm, in Docker on another computer
make test          # Build and run the unit tests on this computer
```

Dependencies and instructions for each platform are in [docs/building-and-releasing.md](../docs/building-and-releasing.md#device). The Docker build environments are in [docker/](docker/).

## Running

```bash
./behavior_box_device [--name <name>] [port]
```

Run it from the folder containing the executable and `assets/`: `dist/mac/` or `dist/pi/` after building, or the extracted release folder.

| Option | Default | Description |
| --- | --- | --- |
| `--name <name>` | `bbox_device_<ID>` | Device name, 8 to 32 characters of letters, digits, `_`, or `-`. `<ID>` is 8 random uppercase letters and digits, different on every start. On the Pi the name is also the Wi-Fi network's name and password. |
| `port` | `8765` | Port the device listens on for dashboard connections, 1 to 65535 |

Log messages are printed to the terminal and sent to connected dashboards. Press `Esc` to quit, or send the process `SIGINT`, `SIGTERM`, or `SIGHUP`. The shutdown behavior is described in [Device Architecture](../docs/device-architecture.md#safety). Installing and running the device on a Raspberry Pi 5, including wiring, is covered in [docs/setup-and-operation.md](../docs/setup-and-operation.md).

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

To run a macOS release build instead of building, install SDL with `brew install sdl3 sdl3_ttf sdl3_image`, extract `bbox-device-<version>-mac-arm64.tar.gz`, and run `./behavior_box_device` from the extracted folder.

## Troubleshooting

Messages appear in the terminal and in the dashboard's *Console*. Pi setup problems (GPIO access, libraries, access point) are in [docs/setup-and-operation.md](../docs/setup-and-operation.md#problems).

| Message | Cause and fix |
| --- | --- |
| `[Networking] Failed to listen` | The port is in use, for example by another copy of the device. Stop it or choose another port. |
| `[Display] Failed to load font` | `assets/fonts/` is not next to the executable. Run the executable from the build or release folder. |
| `[GPIO] ... lost N edge(s)` | More than 1024 edges arrived between two frames. Presses or releases on that input may be missing from the record. Check the input's wiring and grounding. |
| `[GPIO] Unable to read input edges`, `[GPIO] Unable to switch ... on` or `off` | Reading or setting a GPIO line failed. Only the first failure is logged. Stop the session, restart the device, and check the water valve and lights by hand. |
| `[Storage] Unable to record trial N` | A trial could not be written, for example when the disk is full. The session stops and trials already written are kept. Free space. |
| `[Storage] Unable to create`, `Unable to write session files`, or `Unable to write ..._bbox_taskSettings.raw.json` | The data folder `~/bbox_data` cannot be written. Check permissions and free space. |
| `[Networking] Invalid message for command "..."` | A message had a field of the wrong type, or `session_start` carried an invalid protocol. The message is ignored. The reason follows the command name. |
| `[Session] Timeline item "..." (training stage N) is not implemented on the device` | The protocol uses a training stage with no implementation. See [Implemented Trials](../docs/sessions-and-trials.md#implemented-trials). |

## Source Layout

```text
src/
├── main.cpp                Logging setup and command-line arguments
├── application.{h,cpp}     Main loop, dashboard commands, and messages to dashboards
├── version.h               Device software version
├── platform.h              Whether the build simulates the hardware
├── timing.h                The clock used for every recorded time
├── diagnostics/            Hardware tests requested from the dashboard
├── display/                Stimulus display windows and text rendering
├── hardware/               GPIO interface, input debounce, output pulses, pin numbers, simulated and Pi backends
├── network/                WebSocket server, log forwarding, device name, and Wi-Fi access point
├── session/                Protocol parsing, session running, data recording
│   └── trials/             Trial implementations
├── simulation/             Simulator: key bindings, simulation banner, and status panel
└── storage/                Data root, and data sync to the dashboard
tests/                      Unit tests (doctest), with a fake GPIO backend
```

The main loop and threads are described in [Device Architecture](../docs/device-architecture.md).

## Extending the Device

### Trials

New training stages and trial types are added in `src/session/trials/`. See [src/session/trials/README.md](src/session/trials/README.md).

### Dashboard Commands

Commands from the dashboard are handled in `Application::handleMessage()` in [src/application.cpp](src/application.cpp). To add a command:

1. Add a branch for the command name in `handleMessage()`.
2. Add the command name to [shared/commands.json](../shared/commands.json).
3. Document the command and any reply in [shared/README.md](../shared/README.md).

Hardware tests are added to `kTests` in [src/diagnostics/test_runner.cpp](src/diagnostics/test_runner.cpp), with the outputs to switch on or the inputs to wait for, and to `TEST_COMMANDS` in [shared/commands.json](../shared/commands.json). Test behavior is described in [shared/README.md](../shared/README.md#dashboard-to-device).

### Messages to the Dashboard

Use `server_.broadcast()` with a JSON object containing a `type` field. The dashboard ignores message types it does not know, so the dashboard must be updated to receive a new type (see [dashboard/README.md](../dashboard/README.md#adding-a-device-message)).

### Inputs and Outputs

Inputs and outputs are listed in [src/hardware/channels.h](src/hardware/channels.h). To add a channel:

1. Add it to the `Input` or `Output` enum, increase `kInputCount` or `kOutputCount`, and add its message name to `kInputNames` or `kOutputNames`.
2. Add its pin and polarity to `kInputs` or `kOutputs` in [src/hardware/pins.h](src/hardware/pins.h), at the same position as in the enum.
3. Add a row to `kControls` in [src/simulation/controls.h](src/simulation/controls.h) so it appears in the simulation panel, with a key if it should be controllable.
4. Add the name to `InputChannel` and `INPUT_CHANNELS` in the dashboard so it appears in *Input Status*.

### Stimuli

Trials show images by file name. Images are loaded from `assets/stimuli/` next to the executable, so place PNG or BMP files in `device/assets/stimuli/` and rebuild. Images are scaled to fit the display and centered.

### Version

Update `kDeviceVersion` in [src/version.h](src/version.h) for each release. See [Versions](../docs/building-and-releasing.md#versions).

## Documentation

See the [documentation index](../docs/README.md).

## License

Licensed under the [Creative Commons Attribution-NonCommercial-ShareAlike 4.0 International License](http://creativecommons.org/licenses/by-nc-sa/4.0/), as described in the [top-level README](../README.md#license). IXWebSocket, spdlog, nlohmann/json, and doctest in `third_party/` and the IBM Plex fonts in `assets/fonts/` are distributed under their own licenses, included alongside them. Release packages include the third-party licenses in `licenses/`.
