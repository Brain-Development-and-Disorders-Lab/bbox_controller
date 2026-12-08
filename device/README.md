# Device

The device application runs on the behavior box. It reads the levers and nose poke, drives the lights, water valve, and stimulus displays, runs sessions sent from the dashboard, and records session data. On macOS it runs in simulation mode, with the keyboard standing in for the box's inputs.

## Status

Version 1.4.0. Current limitations:

* Only training stage 1 and intervals are implemented. A protocol using stages 2 to 6 is rejected when the session starts.
* Stage 1 uses only the ITI and valve parameters. The other protocol parameters are not used yet.
* The WebSocket server has no authentication or encryption, and accepts commands from any client that connects.

## Building

```bash
make mac           # macOS, simulation mode
make pi            # Raspberry Pi 5, run on the Pi
make pi-trixie     # Raspberry Pi OS Trixie, in Docker on another computer
make pi-bookworm   # Raspberry Pi OS Bookworm, in Docker on another computer
make test          # Build and run the unit tests on this computer
```

Dependencies and step-by-step instructions for macOS, Raspberry Pi OS Trixie, Raspberry Pi OS Bookworm, and Docker are in [docs/building-and-releasing.md](../docs/building-and-releasing.md#device). The Docker build environments are in [docker/](docker/).

## Running

```bash
./behavior_box_device [--name <name>] [port]
```

Run it from the folder containing the executable and `assets/`: `dist/mac/` or `dist/pi/` after building, or the extracted release folder.

| Option | Default | Description |
| --- | --- | --- |
| `--name <name>` | `bbox_device_<ID>` | Device name. Must be 8 to 32 characters of letters, digits, `_`, or `-`. |
| `port` | `8765` | Port the device listens on for dashboard connections, 1 to 65535 |

The device exits with code 1 if an option is invalid or it cannot claim the GPIO pins, start its displays, or start its server, or if an unhandled error ends the main loop. Log messages are printed to the terminal and sent to connected dashboards.

Without `--name`, the device names itself `bbox_device_<ID>` on each start, where `<ID>` is 8 random uppercase letters and digits, so the name changes every time. On the Raspberry Pi the name is also the Wi-Fi network's name and password (see [Raspberry Pi](#raspberry-pi)), so use `--name` to keep it fixed.

When no session is running, each display shows whether a dashboard is connected, the device's name, and its network address. Press `Esc` at any time to quit, or send the process `SIGINT`, `SIGTERM`, or `SIGHUP`. A running session is stopped and its data saved first, and the outputs are switched off.

### Simulation Mode

On macOS two windows stand in for the box's displays: *Behavior Box - Display 1 (L)* is the primary (left) display, and *Behavior Box - Display 2 (R)* is the secondary (right) display. An orange banner marks simulation mode, and a panel on the left display shows the state of each input and output. Closing either window quits the application.

![The left simulated display, showing the simulation banner, the input status panel with each channel's key, and the dashboard connection message with the device's address](device.png)

Hold a key to activate the matching input or output. Simulated inputs are debounced like the box's, so an input changes 10 ms after its key is pressed or released:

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

### Raspberry Pi

Installing the device on a Raspberry Pi 5, wiring the box, and checking the hardware are covered in [docs/setup-and-operation.md](../docs/setup-and-operation.md). On the Pi, the device:

* Switches the Pi's Wi-Fi to an access point named after the device, with the device name as its password. See [Network](../docs/setup-and-operation.md#network).
* Claims the GPIO pins listed in [Wiring](../docs/setup-and-operation.md#wiring), and exits if it cannot.
* Opens a fullscreen window on each connected display, up to two.

## Session Data

Sessions are saved under `~/bbox_data/Subjects/<subject>/<yyyy-mm-dd>/<NNN>/`, one trial at a time as each finishes. The files and their fields are described in [docs/data.md](../docs/data.md).

## Troubleshooting

These messages appear in the terminal and in the dashboard's *Console*.

| Message | Cause |
| --- | --- |
| `[Networking] Failed to listen` | The port is already in use, for example by another running copy of the device. Stop it or choose another port. |
| `[Display] Failed to load font` | `assets/fonts/` is not next to the executable. Run the executable from the build or release folder, which contains `assets/`. |
| `[Display] Failed to initialize SDL` | SDL3, SDL3_ttf, or SDL3_image is missing, or SDL cannot open a display. See [docs/building-and-releasing.md](../docs/building-and-releasing.md#dependencies). |
| `[Networking] Unable to run nmcli` or `nmcli failed to start the access point` | NetworkManager is not available, or the user lacks permission to manage connections. The device keeps running on its existing network. |
| `[GPIO] /dev/gpiochip0 is "...", not "pinctrl-rp1"` | The device is not running on a Raspberry Pi 5, or the kernel numbers the header chip differently. `gpiodetect` lists the chips. |
| `[GPIO] Unable to claim the GPIO pins` | The user is not in the `gpio` group, or another process holds a pin. See [docs/setup-and-operation.md](../docs/setup-and-operation.md#problems). |
| `[GPIO] ... lost N edge(s), the kernel's event buffer overflowed` | More edges arrived between two frames than the kernel can hold (1024), usually from a long burst of electrical noise or a chattering contact, or a stalled main loop. Presses or releases on that input may be missing from the record. Check the input's wiring and grounding. |
| `[GPIO] Unable to read input edges` | Reading the GPIO lines failed. Inputs keep their last level until reads succeed again, so presses are missed meanwhile. Stop the session and restart the device. |
| `[GPIO] Unable to switch ... on` or `off` | Setting an output pin failed. A failed switch-off is retried every millisecond until it succeeds. Only the first failure is logged, so if outputs stop responding, check the water valve and lights by hand. |
| `[Display] VSync is unavailable, stimulus times will be less accurate` | The first display's renderer does not support VSync. The main loop runs as fast as it can, and stimulus times are when frames were submitted rather than shown. |
| `[Networking] Invalid message for command "..."` | A dashboard message had a field of the wrong type. The message is ignored. This points to a dashboard bug or an incompatible dashboard version. |
| `[Storage] Unable to record trial N` | Writing a trial to the session files failed, usually because the disk is full. The session continues, but that trial is missing from the files, and so is every later trial until the session ends. Stop the session and free space. |
| `[Storage] Session in ... was not saved completely` or `Unable to close the session` | Closing the session files failed. Trials already written are kept, but the final settings (end time, end state, and totals) may be missing. |
| `[Session] Unable to start the first trial` | The session's first trial failed to start. The session is recorded as stopped. |
| `[Session] No active trial, stopping the session` | A later trial failed to start. The session is stopped and saved. |
| `Unhandled error in the main loop` | An unexpected error stopped the device. It shut down normally, switching every output off, and exited with code 1. The rest of the message describes the error. |
| `Invalid name` | The `--name` value is not 8 to 32 characters of letters, digits, `_`, or `-`. |
| `[Session] A subject is required to start a session` | The `session_start` command had an empty subject. |
| `[Session] Timeline item "..." (training stage N) is not implemented on the device` | The protocol uses a training stage with no implementation. See [Trials](src/session/trials/README.md). |
| `[Session] Invalid protocol` | The protocol sent by the dashboard is missing a required field, has the wrong format or version, or has a value out of range: a negative duration, a minimum above its maximum, or `valve_open_ms` above 10,000 ms. |
| `[Storage] Unable to create`, `Unable to write session files`, or `Unable to write ..._bbox_taskSettings.raw.json` | The data folder `~/bbox_data` cannot be written. Check permissions and free space. |
| `[Storage] Skipping ... until its session ends` | Data sync skipped the session that is currently recording. Sync again after it ends. |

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

The main loop in `Application::run()` runs once per display frame. Each frame it handles window and keyboard events, reads the inputs, handles commands received from dashboards, updates hardware tests and the active session, sends the next files of a data sync, sends input changes to dashboards, and draws the displays.

## Extending the Device

### Trials

New training stages and trial types are added in `src/session/trials/`. See [src/session/trials/README.md](src/session/trials/README.md).

### Dashboard Commands

Commands from the dashboard are handled in `Application::handleMessage()` in [src/application.cpp](src/application.cpp). To add a command:

1. Add a branch for the command name in `handleMessage()`.
2. Add the command name to [shared/commands.json](../shared/commands.json).
3. Document the command and any reply in [shared/README.md](../shared/README.md).

Hardware tests are added to `kTests` in [src/diagnostics/test_runner.cpp](src/diagnostics/test_runner.cpp), with the outputs to switch on or the inputs to wait for, and to `TEST_COMMANDS` in [shared/commands.json](../shared/commands.json). Output tests switch an output on for the duration sent by the dashboard. Input tests wait up to 10 seconds for an input to be triggered.

### Messages to the Dashboard

Use `server_.broadcast()` with a JSON object containing a `type` field. The dashboard ignores message types it does not know, so the dashboard must be updated to receive a new type (see [dashboard/README.md](../dashboard/README.md#adding-a-device-message)).

### Inputs and Outputs

Inputs and outputs are listed in [src/hardware/channels.h](src/hardware/channels.h). To add a channel:

1. Add it to the `Input` or `Output` enum, increase `kInputCount` or `kOutputCount`, and add its message name to `kInputNames` or `kOutputNames`. For an input, also add its debounce period to `kInputDebounce`. An input without an entry is not debounced.
2. Add its pin and polarity to `kInputs` or `kOutputs` in [src/hardware/pins.h](src/hardware/pins.h), at the same position as in the enum.
3. Add a row to `kControls` in [src/simulation/controls.h](src/simulation/controls.h) so it appears in the simulation panel, with a key if it should be controllable.
4. Add the name to `InputChannel` and `INPUT_CHANNELS` in the dashboard so it appears in *Input Status*.

### Stimuli

Trials show images by file name. Images are loaded from `assets/stimuli/` next to the executable, so place PNG or BMP files in `device/assets/stimuli/` and rebuild. Images are scaled to fit the display and centered.

### Version

Update `kDeviceVersion` in [src/version.h](src/version.h) for each release. The version is printed at startup and sent to the dashboard when it connects, and must match the release tag and the dashboard version.

## Documentation

| Document | Contents |
| --- | --- |
| [docs/setup-and-operation.md](../docs/setup-and-operation.md) | Setting up a behavior box, wiring, hardware checks |
| [docs/building-and-releasing.md](../docs/building-and-releasing.md) | Build dependencies and instructions for each platform |
| [docs/device-architecture.md](../docs/device-architecture.md) | Main loop, threads, GPIO, displays, network, commands, hardware tests |
| [docs/sessions-and-trials.md](../docs/sessions-and-trials.md) | Session lifecycle, the trial interface, statistics, implemented trials |
| [docs/data.md](../docs/data.md) | Session data files and data sync |
| [src/session/trials/README.md](src/session/trials/README.md) | Implementing new trials |
| [shared/README.md](../shared/README.md) | WebSocket messages and the protocol file format |

## License

Licensed under the [Creative Commons Attribution-NonCommercial-ShareAlike 4.0 International License](http://creativecommons.org/licenses/by-nc-sa/4.0/), as described in the [top-level README](../README.md#license). IXWebSocket, spdlog, nlohmann/json, and doctest in `third_party/` and the IBM Plex fonts in `assets/fonts/` are distributed under their own licenses, included alongside them. Release packages include the third-party licenses in `licenses/`.
