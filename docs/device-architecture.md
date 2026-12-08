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
2. Reads the input edges with `Gpio::poll()` and accepts the debounced changes (see [Hardware](#hardware)).
3. Handles every command received since the last iteration.
4. Updates hardware tests.
5. Updates the active session.
6. Sends the next files of a data sync in progress (see [Data](data.md#data-sync)).
7. Sends `device_info` and `session_state` if the number of connections has changed, and updates the on-screen connection message.
8. Sends `input_state` if anything changed. It is also sent after a connection change.
9. Draws every display.

Rendering uses VSync on the first display, so the loop runs once per display refresh. A warning is logged if VSync is unavailable. The frame rate does not limit the precision of recorded times: input changes, output changes, and stimuli are each timed when they happened, not when the loop handled them (see [Hardware](#hardware) and [Displays](#displays)). Pressing `Esc`, closing a simulator window, or sending the process `SIGINT`, `SIGTERM`, or `SIGHUP` stops any running session (recording it), switches all outputs off, stops the server, and closes the displays. An unhandled error in the main loop takes the same shutdown path and exits with code 1. A dashboard message with a field of the wrong type is logged and dropped. `SIGKILL` and crashes cannot be handled, and GPIO lines then keep their last value.

## Threads

| Thread | Work |
| --- | --- |
| Main | SDL events, command handling, tests, session, rendering, outgoing `broadcast()` calls |
| IXWebSocket server threads | Accept connections and queue incoming messages. A message that is not a JSON object is logged by size and dropped. Up to 1000 messages are queued for the main loop, newer ones are dropped if it stalls. |
| GPIO pulse thread (started by the first pulse) | Switches pulsed outputs off at their deadlines |
| spdlog worker (1 thread, 8192-entry queue, oldest dropped on overflow) | Writes logs to stdout and sends them to dashboards |

## Hardware

The box has three inputs (`LeftLever`, `RightLever`, `NosePoke`) and four outputs (`LeftLeverLight`, `RightLeverLight`, `NoseLight`, `WaterValve`). The rest of the device uses them through one class, `Gpio`, which owns a platform-specific backend.

| File | Contents |
| --- | --- |
| `hardware/channels.h` | The `Input` and `Output` enums, their message names, debounce periods, and the edge and change records |
| `hardware/gpio.{h,cpp}` | `Gpio`: debouncing, output pulses, and the output change log, the same on every platform |
| `hardware/gpio_backend.h` | `GpioBackend`, the interface a backend implements: `open()`, `readEdges()`, `setOutput()`, and `edgeLatency()` |
| `hardware/gpio_backend_pi.{h,cpp}` | `PiGpioBackend`, the Pi build's backend |
| `hardware/gpio_backend_sim.h` | `SimulatedGpioBackend`, the simulator's backend |
| `hardware/debouncer.h` | `Debouncer`, used by `Gpio` for each input |
| `hardware/pins.h` | The Pi's wiring, used by `PiGpioBackend` |

| Backend | Used when | Behavior |
| --- | --- | --- |
| `SimulatedGpioBackend` | macOS build | Inputs are set from the keyboard through `simulate()`. Each key press or release is an edge timed when the main loop handles the SDL event, and is debounced like a hardware input. Outputs exist only as `Gpio`'s state. |
| `PiGpioBackend` | Pi build (`TARGET_PI`) | Pins claimed with libgpiod 2 (C++ bindings). Inputs are read as kernel-timestamped edge events. |

`Gpio` calls its backend with its lock held, so backends need no locking. Its destructor stops the pulse thread, then switches every output off through the backend, which it destroys last.

`Application::run()` calls `Gpio::open()` before opening the displays, and exits with code 1 if it fails. It calls `Gpio::poll()` once per frame, before commands, tests, and the session run. Every reader sees the same input values within a frame.

### Input Timing and Debounce

Each input change is timed at the edge that started it, independent of the frame rate.

* `PiGpioBackend` requests edge events on both edges of every input. The kernel timestamps each edge in its interrupt handler with `CLOCK_MONOTONIC`, the clock behind the device's `Clock` (`std::chrono::steady_clock`), so edge times and session times are directly comparable.
* `poll()` reads the edges and passes them to a `Debouncer` per input (`hardware/debouncer.h`). Edges closer together than the input's debounce period form a burst. Once the input has had no edge for the period, the burst has settled: if it ended at a new level, the input changed at the time of the burst's first edge. If it returned to its previous level, it was a glitch and is ignored.
* A change is therefore accepted one debounce period after its last edge, and is recorded with the time of its first. Trial code reacts to it in the frame it is accepted. Changes shorter than the debounce period are ignored.
* Debounce periods are `kInputDebounce` in `hardware/channels.h`, one per input, 10 ms by default. Zero disables debouncing for that input.
* `poll()` settles changes up to 1 ms before it was called on the Pi, since an edge is timestamped slightly before the kernel queues it.
* The kernel's own debounce is not used. The Pi 5's RP1 chip has no hardware debounce, and the kernel's software debounce timestamps an event when its timer expires, not when the edge happened.
* The kernel buffers up to 1024 edge events between polls and drops the oldest when full. Each line's events are numbered, and a gap is logged as lost edges.
* The starting level of each input is read when the pins are claimed, so an input already active then is not a change.

### Output Timing

`Gpio::write()` sets an output immediately and cancels any pulse on it. `Gpio::pulse()` switches an output on, and a background thread switches it off at the deadline, timed from the moment it was switched on. Near a deadline the thread waits in steps of at most 1 ms and spins for the final 2 ms, because long timed waits can wake several milliseconds late. A failed switch-off, whether at the end of a pulse or from `write()` (trial and session ends, hardware tests, shutdown), is retried every millisecond by the pulse thread until it succeeds, and `pulsing()` stays true until then. Once the thread has stopped, during destruction, it is retried in place up to 100 times. Every output change is logged with the time its pin was set, and the session record uses these times.

### Pi Backend

`PiGpioBackend` supports only the Raspberry Pi 5. `open()` opens `/dev/gpiochip0`, checks its label is `pinctrl-rp1` (the RP1 chip behind the 40-pin header, whose line offsets equal BCM numbers), and requests all seven pins in one line request with the consumer name `behavior_box_device`. Inputs use the internal pull-up, and outputs start inactive. Each channel's pin and polarity (`activeLow`) come from `kInputs` and `kOutputs` in `hardware/pins.h`, ordered like the `Input` and `Output` enums. A failed read keeps the previous input levels and is logged once until reads succeed again. A failed write is logged once until writes succeed again, and leaves the output's recorded state unchanged. Released pins keep their last value, so `Gpio`'s destructor switches every output off before the backend releases them.

The pin numbers and polarity are listed in [Setup and Operation](setup-and-operation.md#wiring).

## Displays

`display/` manages the stimulus displays.

* Pi build: one borderless fullscreen window per connected display, up to two, with the cursor hidden. A display that fails to open is skipped. The application exits if none open.
* macOS build: two 720×450 windows side by side, titled *Behavior Box - Display 1 (L)* and *Behavior Box - Display 2 (R)*.
* The first display is `Left` and the second is `Right` for stimulus purposes. If only one display is open, `Right` stimuli are not shown.
* `render()` records when each display's frame was presented, the time `SDL_RenderPresent()` returned. With VSync, presenting the first display waits for its next refresh. The second display has no VSync and is presented immediately after. Stimulus times in the session record are these presentation times, see `DisplayManager::presentedAt()`. The time a stimulus physically appears also includes the display's own latency, which only an external sensor such as a photodiode can measure.
* When no session is running, each display shows its title, the connection state (*Waiting for connection...* or *Connected to Dashboard*), the device name, and `<IP>:<port>`. The IP is the first active non-loopback IPv4 address, read once at startup. This text is hidden while a session runs.
* Stimuli are a background fill color and an optional image. Images load from `assets/stimuli/` next to the executable, are scaled to fit with their aspect ratio preserved, and are cached per display. Every image in the folder is loaded when the displays open, so showing one does not wait for it to load. An image added after start-up is loaded the first time it is shown. No stimulus images are included in the repository, and no implemented trial shows stimuli.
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
| `data_sync` | `DataSync::start()` in `storage/data_sync.cpp`, which sends the files over the following frames. See [Data](data.md#data-sync). |
| A `test_*` command | `TestRunner::start()`, or reported `failed` if a session is running |
| Anything else | A warning is logged. |

## Hardware Tests

`diagnostics/test_runner.cpp` runs the tests.

| Command | Type | Behavior |
| --- | --- | --- |
| `test_water_delivery` | Output | Water valve on for `parameter` ms |
| `test_led_levers` | Output | Both lever lights on for `parameter` ms |
| `test_led_port` | Output | Nose light on for `parameter` ms |
| `test_displays` | Display | Every display filled white for `parameter` ms |
| `test_input_levers` | Input | Passes once each lever has been activated (not necessarily together). Fails after 10 s. |
| `test_input_ir` | Input | Passes once the nose poke is activated. Fails after 10 s. |

* Tests are defined in `kTests`, each with the outputs it pulses or the inputs it waits for.
* Input tests count every accepted activation from `Gpio::inputChanges()`, so a press shorter than a frame is not missed.
* Output tests pass when their duration ends. A duration outside 1–10,000 ms (`kMaxPulse` in `hardware/channels.h`) is reported `failed` without switching anything on.
* Sending a test that is already running cancels and restarts it.
* Tests do not run during a session: a test command sent while one is running is reported `failed`, and starting a session cancels any running tests, reporting each as `failed`.

## Simulation

Every build except the Pi build simulates the hardware: `kSimulated` in `platform.h` is true unless `TARGET_PI` is defined. `Application` then creates a `Simulator` (`simulation/simulator.h`) around the `SimulatedGpioBackend`. It maps keys to channels, and draws an orange *Simulation Mode Active* banner on both windows and an input status panel on the left window. Holding a key sets a channel:

| Key | Channel |
| --- | --- |
| `1` | Left lever |
| `2` | Right lever |
| `Space` | Nose poke |
| `J` | Left lever light |
| `L` | Right lever light |
| `K` | Nose light |

The water valve has no key.
