The device application runs on the Raspberry Pi 5 in each behavior box. It reads the levers and nose poke, drives the lights, water valve, and displays, runs the sessions started from the [dashboard](Dashboard), and records [session data](Session-Data). Installing it is described in [Installation](Installation). The device's internals are described in [Architecture](#architecture), at the end of this page.

## Starting the Device

The device is started by hand on the Pi. It does not start when the Pi boots. With the displays connected, open a terminal on the Pi and run:

```bash
cd ~/bbox-device-<version>-pi-<os>-arm64
./behavior_box_device
```

The device opens a fullscreen window on each display showing *Waiting for connection...*, the address `<hostname>.local:8765`, and the Pi's IP address. The terminal is hidden behind these windows. Closing the terminal stops the device. The first display is the left display, and the second the right.

The device listens on port 8765. To use another port, give it as the only argument, for example `./behavior_box_device 8766`, and use the same port when [adding the device](Dashboard#adding-a-device).

If the device exits at startup, see [Troubleshooting](#troubleshooting).

## Quitting the Device

1. Stop any running session, or let it finish, and [copy the data](Dashboard#copying-session-data).
2. Press `Esc` on the Pi's keyboard. The device stops any running session, saves it, switches every output off, and quits.
3. Shut the Pi down from the desktop menu, or with `sudo poweroff`, before removing power. Removing power while a session runs loses the trial in progress.

If the device is stopped by a crash, `kill -9`, or loss of power, the outputs, including the water valve, can stay on. Start the device again, or power off the Pi, to switch them off.

## Stimuli

### Gratings

A grating is drawn in a circular patch centered on the display, with the radius from the display settings. Every grating shown by a trial uses these values:

| Property | Vertical bars | Horizontal bars |
| --- | --- | --- |
| Waveform | Sinusoidal | Sinusoidal |
| Contrast | 1 (the full swing allowed by the brightness) | 1 |
| Spatial frequency | 0.04 cycles per degree | 0.04 cycles per degree |
| Motion | Drifting at 2 Hz | Drifting at 2 Hz |
| Drift direction | Toward the subject's nose | Upward |
| Starting phase | 0° | 0° |

#### Luminance

With `G` the brightness as a proportion (0 to 1) and `A` the smaller of `G` and `1 − G`, each pixel inside the circle is set to `G + contrast · A · s`, as an output level from 0 to 255. For a drifting grating:

`s = sin(k·u − φ + phase)`

* `u` is the pixel's distance from the display's center along the bars' axis of variation (horizontal for vertical bars, vertical for horizontal bars), positive in the drift direction.
* `k = 2π · spatial frequency / pixels per degree`.
* `φ = 2π · temporal frequency · n / refresh rate`, where `n` counts frames from 0 at the first frame showing the grating.

Output levels are not gamma corrected. Brightness and contrast are proportions of the pixel value range, not of luminance.

#### Background, Border, and Timing

* Outside the patch and border, and on a display with no grating, the display shows the background at the brightness level.
* The border is drawn outside the circle only while a grating is shown.
* Between sessions and display tests the displays are black and show the device's status.
* The refresh rate is the left display's, read when the device starts, and is shown in the *Console* as `[Display] Opened N display(s) ... refreshing at R Hz`. It is recorded with each session (see [Task Settings](Session-Data#task-settings)).
* Each grating is timed at the frame that first shows it. The display's own latency is not measured.
* Only the left display is synchronized to its refresh.

The display settings and the grating shown in each trial are recorded with the session data (see [Task Settings](Session-Data#task-settings) and [Task Data](Session-Data#task-data)).

## Simulation Mode

Running the device on a Mac without a behavior box, with the keyboard in place of the box's inputs. Protocols, sessions, statistics, and data work as on a box.

### Running on a Mac

1. Install [Homebrew](https://brew.sh), then the display libraries:

   ```bash
   brew install sdl3 sdl3_ttf
   ```

2. Download `bbox-device-<version>-mac-arm64.tar.gz` from the [releases page](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/releases), and extract it.
3. In Terminal, run the device from the extracted folder:

   ```bash
   cd bbox-device-<version>-mac-arm64
   ./behavior_box_device
   ```

4. In the dashboard on the same Mac, add a device with the address `localhost` and port `8765` (see [Adding a Device](Dashboard#adding-a-device)), and connect.

The macOS build requires a Mac with Apple silicon. Session data is stored in `~/bbox_data` on the Mac.

### Displays

Two windows stand in for the box's displays: *Behavior Box - Display 1 (L)* is the left display, and *Behavior Box - Display 2 (R)* is the right display. An orange banner marks simulation mode, and a panel on the left display shows the state of each input and output. Closing either window quits the device.

![The left simulated display, showing the simulation banner, the input status panel with each channel's key, and the dashboard connection message with the device's address](https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/device/simulation-mode.png)

### Keys

Hold a key to activate the matching input or output. As on a box, an input must hold its new state for 10 ms to count.

| Key | Channel |
| --- | --- |
| `1` | Left lever |
| `2` | Right lever |
| `Space` | Nose poke |
| `J` | Left lever light |
| `L` | Right lever light |
| `K` | Nose light |

The water valve has no key. It is shown in the panel when a trial or test opens it.

## Troubleshooting

Device messages appear in the terminal on the Pi and in the dashboard's *Console*. Problems in the dashboard itself are listed in [Troubleshooting](Dashboard#troubleshooting) on the dashboard page.

### At Startup

| Message or symptom | Cause and fix |
| --- | --- |
| `[GPIO] Unable to claim the GPIO pins`, and the device exits | The user is not in the `gpio` group, or another process holds a pin. `gpioinfo` lists each pin's user. See [Prepare the Pi](Installation#1-prepare-the-pi). |
| `[GPIO] /dev/gpiochip0 is "...", not "pinctrl-rp1", is this a Raspberry Pi 5?`, and the device exits | The chip at `/dev/gpiochip0` is not labelled `pinctrl-rp1`, the Raspberry Pi 5's GPIO chip. The device does not claim any pins. Run the device on a Raspberry Pi 5. `gpiodetect` lists each chip and its label. |
| `error while loading shared libraries` | On Trixie, a library from [Prepare the Pi](Installation#1-prepare-the-pi) is not installed. On Bookworm, `lib/` is missing from the device folder. |
| `[Networking] Failed to listen` | The port is in use, for example by another copy of the device. Stop it, or start the device on another port. |
| `[Display] Failed to load font` | The device was not run from its own folder. Run it from the extracted release folder. |
| `[Display] Failed to read the size of display N` | That display is not used. Check its cable and restart the device. |

### During a Session

| Message or symptom | Cause and fix |
| --- | --- |
| `[Networking] Invalid message for command "..."` | The device rejected a command. The reason follows the command name, for example an invalid protocol or display settings, or a different dashboard version. |
| `[Storage] Unable to record trial N` | A trial could not be saved, for example when the Pi's storage is full. The session stops, and trials already saved are kept. Free space on the Pi. |
| `[Storage] Unable to create`, `Unable to write session files`, or `Unable to write` a settings file | `~/bbox_data` cannot be written. Check its permissions and the free space on the Pi. |
| `[Storage] Session in <folder> was not saved completely` | The session's files could not be closed. Trials already written are kept, and the end fields of the task settings may be missing. |
| `[Session] Stopping "<name>" after an error in trial N` | A trial failed. The trial is saved as interrupted and the session stops. The device keeps running. Report the message as a bug (see [Reporting a Bug](Home#reporting-a-bug)). |
| `[Session] The water valve did not open in trial N` | Switching the valve failed. The reward is not counted and no valve time is recorded. Check the valve with *Test Water Delivery*. |
| `[GPIO] <input> lost N edge(s), the kernel's event buffer overflowed` | Presses or releases on that input are missing from the record. Check the input's wiring and grounding. |
| `[GPIO] Unable to read input edges`, `[GPIO] Unable to switch ... on` or `off` | Reading or switching a GPIO pin failed. Only the first failure is shown. Stop the session, restart the device, and check the water valve and lights with the [hardware tests](Dashboard#hardware-tests). |

## Architecture

The device application in `device/src/`. How it connects to the dashboard is in [Overview](Home#overview), the source layout in [device/README.md](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/blob/main/device/README.md#source-layout), and messages in [shared/README.md](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/blob/main/shared/README.md#messages). The trial these components run is described in [The Trial](Dashboard#the-trial), and the recorded files in [Session Data](Session-Data).

### Components

```mermaid
flowchart TB
  Dash["Dashboard"] <-- "WebSocket" --> Server
  subgraph App["Application"]
    Server["DeviceServer"] --- Sink["DashboardSink"]
    Session["SessionRunner"]
    Tests["TestRunner"]
    Sync["DataSync"] --> Storage["Storage"]
    Session --> Context["TrialContext"]
    Session --> Trial["Trial: StageTrial or IntervalTrial"]
    Trial --> Context
    Session --> Writer["SessionWriter"]
    Context --> Gpio["Gpio"]
    Context --> Displays["DisplayManager"]
    Tests --> Gpio
    Tests --> Displays
    Gpio --> Backend["GpioBackend: PiGpioBackend or SimulatedGpioBackend"]
    Sim["Simulator (simulation builds)"] --> Backend
    Displays --> Grating["Grating, TextRenderer"]
  end
  Session -- "session_state, trial_record" --> Server
  Tests -- "test_state" --> Server
  Sync -- "data_sync_started, data_file, data_sync_complete" --> Server
  Writer --> Data[("~/bbox_data")]
  Storage --> Data
  Backend --> Pins["GPIO pins"]
  Displays --> Screens["Displays"]
```

`Application` creates the components in the diagram, except: `DashboardSink`, created in `main.cpp`; `TextRenderer`, created by `DisplayManager`; and `Trial`, `TrialContext`, and `SessionWriter`, held by `SessionRunner`. `Grating` is a value type. Messages to the dashboard pass through callbacks that call `DeviceServer::broadcast()`.

* `Application` owns every component and runs the main loop. `main.cpp` sets up logging, creates the `DashboardSink`, and parses `[port]` before creating `Application`.
* `Gpio` is the single interface to the box's three inputs and four outputs. It debounces inputs, pulses outputs, and logs output changes with their times. It owns a `GpioBackend`: `PiGpioBackend` (Pi build, Raspberry Pi 5 only) or `SimulatedGpioBackend` (every other build, driven by `Simulator` from the keyboard). Pin numbers are in `hardware/pins.h`.
* `DisplayManager` draws up to two displays. The first is `Left` and the second `Right`. Only the first uses VSync. The main loop runs once per refresh of the first display. Between `startStimuli()` and `stopStimuli()` it draws the background and [gratings](#grating-rendering), otherwise the device's status.
* `DeviceServer` runs the WebSocket server and queues incoming messages. `DashboardSink` forwards log records to connected dashboards and keeps the last 200 for replay on connection.
* `SessionRunner` runs a protocol's stage on repeat, alternating training and interval trials. Trials act through `TrialContext`, and `SessionWriter` records them.
* `TestRunner` runs hardware tests, `DataSync` sends data files.

### Main Loop

`Application::run()` initializes SDL, claims the GPIO pins, opens the displays, and starts the server. Startup exits with code 1 if any step fails. Each iteration then:

1. Handles SDL events: quit, window close, `Esc`, and the simulator's keys.
2. Reads input edges with `Gpio::poll()`.
3. Handles every command received since the last iteration. A message that fails validation is logged and dropped (see [Dashboard to Device](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/blob/main/shared/README.md#dashboard-to-device)).
4. Updates hardware tests, then the active session, then any data sync.
5. If a dashboard connected since the last iteration, sends `device_info`, `session_state`, and the session's `trial_record` messages. If the number of connected dashboards changed, updates the on-screen connection text.
6. Sends `input_state` if any input or output changed, and after step 5.
7. Draws every display.

### Threads

| Thread | Work |
| --- | --- |
| Main | Everything in the main loop, and outgoing `broadcast()` calls |
| IXWebSocket server threads | Accept connections and queue incoming messages. A message that is not a JSON object is logged by size and dropped. The queue has no size limit. |
| `Gpio` pulse thread, started by the first pulse | Switches pulsed outputs off at their deadlines |
| spdlog worker | Writes logs to stdout and dashboards. 8192-entry queue, oldest dropped on overflow. |

### Timing

* Input changes are timed at the edge that started them, from the kernel's `CLOCK_MONOTONIC` timestamps, which share a clock with `Clock` (`std::chrono::steady_clock` underneath).
* Output changes are timed when the pin was set.
* Stimuli are timed when the frame showing them was presented (`DisplayManager::presentedAt()`).

#### Input Debounce

Every input uses one debounce period, `kInputDebounce` (10 ms) in `hardware/channels.h`. `Gpio::poll()` passes each input's edges to a `Debouncer`.

* Edges closer together than the period form a burst. Once the input has had no edge for the period, the burst has settled.
* If the burst ended at a new level, the input changed at the time of the burst's first edge. Otherwise the burst is ignored.
* A change is accepted one period after its last edge and recorded with the time of its first. Changes shorter than the period are ignored.
* Trial code sees an accepted change in the frame it is accepted. `Gpio::inputChanges()` lists the changes accepted by the last `poll()`, in time order for each input, not across inputs.
* An input already active when the pins are claimed does not count as a change.

### Safety

* Outputs are switched off on every shutdown path: `Esc`, closing a simulator window, `SIGINT`, `SIGTERM`, `SIGHUP`, and an unhandled error in the main loop (exit code 1). Shutdown stops and records any running session, calls `Gpio::resetOutputs()`, stops the server, and closes the displays. A failure while stopping the session does not skip `resetOutputs()`. `Gpio`'s destructor also switches every output off.
* `SIGKILL` and crashes cannot be handled. Outputs keep their last value.
* Every trial start and end switches all outputs off.
* `Gpio::pulse()` switches an output on, and the pulse thread switches it off at the deadline, timed from the switch-on. The thread waits in steps of at most 1 ms.
* A failed switch-off, from a pulse or from `Gpio::write()`, is retried every millisecond by the pulse thread until it succeeds. `pulsing()` stays true until then. During destruction, when the thread has stopped, it is retried in place up to 100 times.
* `kMaxPulse` (10,000 ms) in `hardware/channels.h` is the longest output pulse. It limits hardware test durations (1 to `kMaxPulse` ms) and the stage's `valve_time_ms`. Longer values are rejected.

### Sessions

`SessionRunner` in `session/` runs a session. Writing trials is covered in [Trials](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/blob/main/device/src/session/trials/README.md), and the `TrialContext` interface in [trial_context.h](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/blob/main/device/src/session/trial_context.h).

#### Session Lifecycle

`Application` first checks the `session_start` message: a `dashboard_version` equal to the device's version, a `dashboard_commit`, the protocol (see [Protocol Parsing](#protocol-parsing)), the display settings, and a subject that is not blank. A message that fails a check is dropped and logged as `[Networking] Invalid message`, and the running session continues. It then stops any running hardware tests and calls `SessionRunner::start()`, which:

1. Stops any running session.
2. Prepares the displays and hides the on-screen connection text. If that fails, the session is rejected.
3. Opens the session files. If they cannot be created, the session is rejected.
4. Resets the statistics and starts the first trial.

Each rejection is logged as an error. The device sends no other reply.

The runner alternates a `StageTrial` running the protocol's stage with an `IntervalTrial`, creating a new `Trial` object for each, until the session ends. Trial numbers count from 0 across the whole session, intervals included.

| End state | Cause |
| --- | --- |
| `completed` | `session_duration_min` has passed. The trial in progress is recorded with its end time set to the frame in which the duration passed, including that frame's input changes. |
| `stopped` | `session_stop`, a new `session_start`, the device shutting down, a trial that cannot be recorded, or an exception thrown by a trial. The trial in progress is recorded with its end time set to the stop time, except when the trial cannot be recorded. After `session_stop`, a new `session_start`, or a shutdown, input changes and stimulus presentations in the frame of the stop are not recorded. |

If a trial cannot be written, the device logs `[Storage] Unable to record trial N`, then `[Session] Stopping "<name>", unable to record trials`, and stops the session. If a trial's `begin()` or `update()` throws, the device logs `[Session] Stopping "<name>" after an error in trial N: <message>`, records the trial as interrupted, and stops the session.

#### Trial Cycle

For each trial:

1. `TrialContext::begin()` switches every output off, clears the displays, and starts a new record.
2. The trial's `begin()` is called once.
3. Every frame, `TrialContext::sample()` records the stimuli presented since the last frame, the input changes accepted by `Gpio::poll()`, and the output changes logged by `Gpio`. Then the trial's `update()` is called.
4. When the trial calls `complete()`, the runner records it in the same frame and starts the next trial.
5. `TrialContext::finish()` switches every output off, clears the displays, closes any open state, counts the trial in the statistics, and returns the record.

`begin()`, `sample()`, and `finish()` are private to `SessionRunner`.

#### Stage Trial

`StageTrial` (`trials/stage_trial.cpp`) implements the trial described in [Protocols](Dashboard#the-trial). The stimulus display, and the orientation with `vertical_and_horizontal`, are each chosen with `coinFlip()`. The generator is seeded randomly when the device starts. Tests fix the seed. Vertical bars use the default `Grating`, and horizontal bars set `orientation` `Horizontal` and `direction` `Up`.

`SessionRunner` counts the lever presses for [bias correction](Dashboard#bias-correction) from the records of each training trial and the interval trial after it, and passes the required lever to the next `StageTrial`.

#### Session Counters

`n_trials`, `n_correct_trials`, and `n_rewards` are counted by `TrialContext::finish()` and `deliverWater()`. They are sent in `session_state` and recorded as `NTRIALS`, `NTRIALS_CORRECT`, and `NREWARDS` (see [Task Settings](Session-Data#task-settings)).

### Protocol Parsing

`parseProtocol()` in `session/protocol.cpp` checks:

* `format` is `bbox-protocol` and `format_version` is `2`.
* `metadata.name` and `session_duration_min` are present, with `session_duration_min` at least 1.
* Every stage field is present, with a listed value or the right type. Durations and `session_duration_min` are whole numbers within the range of `int`: a value with a fraction, including one written as `1000.0`, is rejected. Durations are not negative, `valve_time_ms` is between 1 and `kMaxPulse`, and `bias_correction.max_presses` is a whole number of at least 1.
* `correct_lever` requires a stimulus. `vertical_and_horizontal` requires `correct_lever`. Enabled bias correction requires `any_lever`. An enabled error timeout has a positive `duration_ms`.
* Unknown fields are ignored. Fields the stage does not use are read but have no effect.

The dashboard validates protocols more strictly (see [Protocol Editor](Dashboard#protocol-editor)). A rejected protocol is logged and the message is dropped. The device saves the protocol object as received with the session data.

### Grating Rendering

The grating code is in `display/grating.{h,cpp}`, and `DisplayManager` draws it. A trial shows a grating with `TrialContext::showGrating(side, grating)` and removes it with `clearDisplays()`. `Grating` fields:

| Field | Values | Default |
| --- | --- | --- |
| `motion` | `Drift`, `Counterphase` | `Drift` |
| `orientation` | `Vertical`, `Horizontal` | `Vertical` |
| `direction` | `Forward`, `Backward` (vertical), `Up`, `Down` (horizontal) | `Forward` |
| `spatial_frequency_cpd` | 0 to 0.8 cycles per degree | 0.04 |
| `temporal_frequency_hz` | 0 to 15 Hz | 2 |
| `contrast` | 0 to 1 | 1 |
| `phase_deg` | Any finite value | 0 |
| `wave` | `Sine`, `Square` | `Sine` |

`showGrating()` throws `std::invalid_argument` for a value outside these ranges, or a direction that does not apply to the orientation.

The luminance of a drifting sine grating is given in [Luminance](#luminance). The other options use the same terms:

| Option | Carrier `s` |
| --- | --- |
| `Counterphase` | `sin(k·u + phase) · sin(φ)` |
| `Square` | The spatial `sin` replaced with 1 where it is zero or positive and −1 where it is negative |
| `spatial_frequency_cpd` 0 | The whole patch flickers |

Forward is +x on the left display and −x on the right display.

#### Drawing

Each frame the device computes one row (vertical bars) or column (horizontal bars) of levels on the CPU, uploads it to a texture, and stretches it across the patch with nearest-neighbor scaling. A mask texture drawn over it holds the border and background outside the circle. Both are created when the session or display test starts. If they cannot be created, `[Display] Failed to create the grating patch for <display>: <error>` is logged and the session or display test does not start. Pixels are inside the circle or border by the distance of their centers from the display's center.

The display size is `kDisplayWidthCm` × `kDisplayHeightCm` in `grating.h`, mirrored by `DISPLAY_SIZE_CM` in `dashboard/src/lib/display.ts`. The device uses each display's output width in pixels. The radius plus the border must fit on the display: at most `atan(display height / 2 / eye_distance_cm) - border_width_deg`. The device checks the same display settings ranges as the dashboard.

The display test (`test_displays`) uses the default `Grating` on the left display, and `Horizontal` with `Up` on the right display.
