# Device Architecture

* **Last Updated:** December 1, 2026
* **Versions Covered:** Device 1.4.0

The device application in `device/src/`. Session running is covered in [Sessions and Trials](sessions-and-trials.md) and storage in [Data](data.md). Build instructions are in [Building and Releasing](building-and-releasing.md), and running the device in [device/README.md](../device/README.md).

## Startup

`main.cpp` sets up logging, reads the arguments `[--name <name>] [port]`, and resolves the device name.

* Without `--name`, the name is `bbox_device_` followed by 8 random uppercase letters and digits, and it changes on every start.
* A given name must be 8 to 32 characters of letters, digits, `_`, or `-`. An invalid name or port exits with code 1.
* On the Pi build, `main.cpp` then starts the Wi-Fi access point (see [Network](#network)) before creating `Application`.

## Main Loop

`Application::run()` initializes SDL, opens the displays and the WebSocket server, and loops until quit. Each iteration:

1. Handles SDL events: quit, window close, `Esc`, and in simulation the input keys.
2. Samples the inputs with `Gpio::poll()`.
3. Handles every command received since the last iteration.
4. Updates hardware tests.
5. Updates the active session.
6. Sends `device_info` and `session_state` if the number of connections has changed, and updates the on-screen connection message.
7. Sends `input_state` if anything changed. It is also sent after a connection change.
8. Draws every display.

Rendering uses VSync on the first display, so the loop runs once per display refresh. Pressing `Esc` or closing a simulator window stops any running session (recording it), switches all outputs off, stops the server, and closes the displays.

## Threads

| Thread | Work |
| --- | --- |
| Main | SDL events, command handling, tests, session, rendering, outgoing `broadcast()` calls |
| IXWebSocket server threads | Accept connections and queue incoming messages |
| spdlog worker (1 thread, 8192-entry queue, oldest dropped on overflow) | Writes logs to stdout and sends them to dashboards |

## Hardware

`hardware/gpio.h` defines the `Gpio` interface for three inputs (`LeftLever`, `RightLever`, `NosePoke`) and four outputs (`LeftLeverLight`, `RightLeverLight`, `NoseLight`, `WaterValve`).

| Backend | Used when | Behavior |
| --- | --- | --- |
| `MockGpio` | macOS build | Inputs and outputs held in memory. Inputs are set from the keyboard. |
| `PiGpio` | Pi build (`TARGET_PI`) | Pins claimed with libgpiod 2 (C++ bindings). Inputs are sampled by `poll()`, outputs are written immediately. |

`Application::run()` calls `Gpio::open()` before opening the displays, and exits with code 1 if it fails. It calls `Gpio::poll()` once per frame, before commands, tests, and the session run. Every reader sees the same input values within a frame.

`PiGpio` supports only the Raspberry Pi 5. `open()` opens `/dev/gpiochip0`, checks its label is `pinctrl-rp1` (the RP1 chip behind the 40-pin header, whose line offsets equal BCM numbers), and requests all seven pins in one line request with the consumer name `behavior_box_device`. Inputs use the internal pull-up, and outputs start inactive. Each channel's pin and polarity (`activeLow`) come from `kInputs` and `kOutputs` in `hardware/pins.h`, ordered like the `Input` and `Output` enums. A failed read keeps the previous input values and is logged once until reads succeed again. A failed write is logged and leaves the output's recorded state unchanged. Released pins keep their last value. The destructor switches every output off before releasing them.

The pin numbers and polarity are listed in [Setup and Operation](setup-and-operation.md#wiring).

## Displays

`display/` manages the stimulus displays.

* Pi build: one borderless fullscreen window per connected display, up to two, with the cursor hidden. A display that fails to open is skipped. The application exits if none open.
* macOS build: two 720×450 windows side by side, titled *Display 1 (L)* and *Display 2 (R)*.
* The first display is `Left` and the second is `Right` for stimulus purposes. If only one display is open, `Right` stimuli are not shown.
* When no session is running, each display shows its title, the connection state (*Waiting for connection...* or *Connected to Dashboard*), the device name, and `<IP>:<port>`. The IP is the first active non-loopback IPv4 address, read once at startup. This text is hidden while a session runs.
* Stimuli are a background fill color and an optional image. Images load from `assets/stimuli/` next to the executable, are scaled to fit with their aspect ratio preserved, and are cached per display. No stimulus images are included in the repository, and no implemented trial shows stimuli.
* Fonts (IBM Plex) load from `assets/fonts/`. The device fails to start if they are missing.

## Network

`network/` contains the server, log forwarding, naming, and the access point.

* `DeviceServer` runs IXWebSocket's server on its own threads, bound to `0.0.0.0`. Incoming messages that are not JSON objects are logged and dropped. Valid ones are queued under a mutex and drained by the main loop, so all command handling happens on the main thread.
* `DashboardSink` is an spdlog sink that forwards log records to connected clients and keeps the last 200 for replay to new connections.
* `startAccessPoint()` (Pi build only) runs `nmcli device wifi hotspot` on `wlan0`, using connection name `bbox-hotspot`, with the device name as both SSID and WPA2 password. It blocks until `nmcli` exits. On failure it logs an error and the device continues on its existing network. The access point replaces any existing Wi-Fi connection and is not torn down on exit.

The `device_info` message reports the name, version, whether the device is simulated, hostname, OS name and release, start time, and free space on the data root's filesystem at the moment a dashboard connects (`-1` if it cannot be read).

## Commands

`Application::handleMessage()` dispatches on the `command` field.

| Command | Handling |
| --- | --- |
| `session_start` | `parseProtocol()` then `SessionRunner::start()`. Parse errors are logged as `Invalid protocol`. |
| `session_stop` | `SessionRunner::stop()`. Ignored if no session is running. |
| `data_sync` | `Application::syncData()`. See [Data](data.md#data-sync). |
| Anything else | Passed to `TestRunner::start()`. If it is not a known test, a warning is logged. |

## Hardware Tests

`diagnostics/test_runner.cpp` runs the tests.

| Command | Type | Behavior |
| --- | --- | --- |
| `test_water_delivery` | Output | Water valve on for `parameter` ms |
| `test_led_levers` | Output | Both lever lights on for `parameter` ms |
| `test_led_port` | Output | Nose light on for `parameter` ms |
| `test_displays` | Output | Every display filled white for `parameter` ms |
| `test_input_levers` | Input | Passes once each lever has been seen active (not necessarily together). Fails after 10 s. |
| `test_input_ir` | Input | Passes once the nose poke is seen active. Fails after 10 s. |

* Output tests always pass when their duration ends.
* Sending a test that is already running cancels and restarts it.
* Tests are not blocked while a session runs. Trials switch every output off when they start and end, which also turns off an output a test is holding on.

## Simulation

On the macOS build, `simulation/` draws an orange *Simulation Mode Active* banner on both windows and an input status panel on the left window. Holding a key sets a channel:

| Key | Channel |
| --- | --- |
| `1` | Left lever |
| `2` | Right lever |
| `Space` | Nose poke |
| `J` | Left lever light |
| `L` | Right lever light |
| `K` | Nose light |

The water valve has no key.
