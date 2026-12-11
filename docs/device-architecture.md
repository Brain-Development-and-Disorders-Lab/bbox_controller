# Device Architecture

The device application in `device/src/`. Both applications and their connection are in [Architecture](architecture.md). The source layout is in [device/README.md](../device/README.md#source-layout). Session running is in [Sessions and Trials](sessions-and-trials.md), storage in [Data](data.md), and messages in [shared/README.md](../shared/README.md#messages).

## Components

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

`Application` creates every component in the diagram except `Trial`, `TrialContext`, and `SessionWriter`, which `SessionRunner` holds. Messages to the dashboard pass through callbacks that call `DeviceServer::broadcast()`.

* `Application` owns every component and runs the main loop. `main.cpp` sets up logging and parses `[port]` before creating `Application`.
* `Gpio` is the single interface to the box's three inputs and four outputs. It debounces inputs, pulses outputs, and logs output changes with their times. It owns a `GpioBackend`: `PiGpioBackend` (Pi build, Raspberry Pi 5 only) or `SimulatedGpioBackend` (every other build, driven by `Simulator` from the keyboard). Pin numbers are in `hardware/pins.h`.
* `DisplayManager` draws up to two displays. The first is `Left` and the second `Right`. Only the first uses VSync. The main loop runs once per refresh of the first display. Between `startStimuli()` and `stopStimuli()` it draws the background and [gratings](stimuli.md), otherwise the device's status.
* `DeviceServer` runs the WebSocket server and queues incoming messages. `DashboardSink` forwards log records to connected dashboards and keeps the last 200 for replay on connection.
* `SessionRunner` runs a protocol's stage on repeat, alternating training and interval trials. Trials act through `TrialContext`, and `SessionWriter` records them.
* `TestRunner` runs hardware tests, `DataSync` sends data files.

## Main Loop

`Application::run()` initializes SDL, claims the GPIO pins, opens the displays, and starts the server. Startup exits with code 1 if any step fails. Each iteration then:

1. Handles SDL events: quit, window close, `Esc`, and the simulator's keys.
2. Reads input edges with `Gpio::poll()`.
3. Handles every command received since the last iteration. A message that fails validation is logged and dropped (see [Dashboard to Device](../shared/README.md#dashboard-to-device)).
4. Updates hardware tests, then the active session, then any data sync.
5. If a dashboard connected since the last iteration, sends `device_info`, `session_state`, and the session's `trial_record` messages. If the number of connected dashboards changed, updates the on-screen connection text.
6. Sends `input_state` if any input or output changed, and after step 5.
7. Draws every display.

## Threads

| Thread | Work |
| --- | --- |
| Main | Everything in the main loop, and outgoing `broadcast()` calls |
| IXWebSocket server threads | Accept connections and queue incoming messages. A message that is not a JSON object is logged by size and dropped. The queue has no size limit. |
| `Gpio` pulse thread, started by the first pulse | Switches pulsed outputs off at their deadlines |
| spdlog worker | Writes logs to stdout and dashboards. 8192-entry queue, oldest dropped on overflow. |

## Timing

* Input changes are timed at the edge that started them, from the kernel's `CLOCK_MONOTONIC` timestamps, which share a clock with `Clock` (`std::chrono::steady_clock` underneath).
* Output changes are timed when the pin was set.
* Stimuli are timed when the frame showing them was presented (`DisplayManager::presentedAt()`).
* The frame rate does not limit the precision of these times.

### Input Debounce

Every input uses one debounce period, `kInputDebounce` (10 ms) in `hardware/channels.h`. `Gpio::poll()` passes each input's edges to a `Debouncer`.

* Edges closer together than the period form a burst. Once the input has had no edge for the period, the burst has settled.
* If the burst ended at a new level, the input changed at the time of the burst's first edge. Otherwise the burst is ignored.
* A change is accepted one period after its last edge and recorded with the time of its first. Changes shorter than the period are ignored.
* Trial code sees an accepted change in the frame it is accepted. `Gpio::inputChanges()` lists the changes accepted by the last `poll()`, in time order for each input, not across inputs.
* An input already active when the pins are claimed does not count as a change.

## Safety

* Outputs are switched off on every shutdown path: `Esc`, closing a simulator window, `SIGINT`, `SIGTERM`, `SIGHUP`, and an unhandled error in the main loop (exit code 1). Shutdown stops and records any running session, calls `Gpio::resetOutputs()`, stops the server, and closes the displays. A failure while stopping the session does not skip `resetOutputs()`. `Gpio`'s destructor also switches every output off.
* `SIGKILL` and crashes cannot be handled. Outputs keep their last value.
* Every trial start and end switches all outputs off.
* `Gpio::pulse()` switches an output on, and the pulse thread switches it off at the deadline, timed from the switch-on. The thread waits in steps of at most 1 ms.
* A failed switch-off, from a pulse or from `Gpio::write()`, is retried every millisecond by the pulse thread until it succeeds. `pulsing()` stays true until then. During destruction, when the thread has stopped, it is retried in place up to 100 times.
* `kMaxPulse` (10,000 ms) in `hardware/channels.h` is the longest output pulse. It limits hardware test durations (1 to `kMaxPulse` ms) and the stage's `valve_time_ms`. Longer values are rejected.
* Protocol validation is in [Protocols](protocols.md#device).
