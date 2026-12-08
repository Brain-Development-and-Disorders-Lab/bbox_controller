# System Architecture

* **Last Updated:** December 1, 2026
* **Status:** Pre-Deployment
* **Versions Covered:** Dashboard 1.4.0, Device 1.4.0

## 1. Overview and Purpose

The software runs behavioral training sessions on a behavior box. It has two applications:

* **Device** (`device/`, C++17, SDL3): runs on the Raspberry Pi in each box. It reads the box's inputs (left lever, right lever, nose poke IR beam), drives its outputs (left and right lever lights, nose light, water valve) and up to two stimulus displays, runs sessions, and records session data to local storage. On macOS it builds in simulation mode, with the keyboard standing in for the inputs.
* **Dashboard** (`dashboard/`, Electron, React, TypeScript): a desktop application that connects to one or more devices over the network. It starts and stops sessions, runs hardware tests, shows live device state and logs, creates and edits protocol files, and copies session data from devices.

A session runs one protocol for one subject. A protocol is a JSON file defining a timeline of training trials and intervals, plus the timing parameters the trials use.

## 2. System Context & Data Flow

```mermaid
flowchart LR
  subgraph PC["Dashboard computer"]
    R["Renderer (React UI)"] <-- "IPC via preload.js" --> M["Electron main process"]
    M --- F[("settings.json, devices.json, protocol files, synced data")]
  end
  subgraph Box["Behavior box (Raspberry Pi)"]
    S["DeviceServer (WebSocket)"] <--> A["Application main loop"]
    A --> G["GPIO"]
    A --> D["Displays"]
    A --> W[("~/bbox_data")]
  end
  M <-- "ws://ip:8765, JSON text frames" --> S
```

### 2.1 Transport

* The device runs a WebSocket server bound to `0.0.0.0` on port `8765`, or the port given on the command line. Per-message compression is disabled.
* The dashboard's main process opens one client connection per device to `ws://<ip>:<port>`. The renderer never opens sockets itself.
* Each message is one JSON object in a text frame. Dashboard-to-device messages have a `command` field; device-to-dashboard messages have a `type` field. The full message reference is in [shared/README.md](../shared/README.md#messages).
* There is no authentication or encryption. Any client that can reach the port can connect and send commands. Several dashboards can be connected at once; the device accepts commands from all of them and broadcasts every outgoing message to all of them.

### 2.2 Connection Sequence

When a dashboard connects, the device sends, in order:

1. Up to 200 recent `log` messages, from an in-memory ring buffer.
2. `device_info`, `session_state`, and `input_state`, sent from the main loop on the next frame. These go to every connected dashboard, not only the new one.

### 2.3 Message Flows

| Flow | Sequence |
| --- | --- |
| Start session | Dashboard sends `session_start` with the subject and the full protocol object. The device parses it, checks every timeline item has an implementation, stops any running session, creates the session folder, and sends `session_state` (`running`). On failure the device logs an error and sends nothing else. |
| Session progress | The device sends `session_state` when each trial starts, when the statistics change mid-trial, and when the session ends (`completed` or `stopped`). |
| Stop session | Dashboard sends `session_stop`. The device records the trial in progress, closes the session files, and sends `session_state` (`stopped`). |
| Hardware test | Dashboard sends a `test_*` command with a `parameter` (duration in ms). The device sends `test_state` with `running`, then `passed` or `failed`. |
| Input state | The device compares every input and output each frame and sends `input_state` with all seven values when any of them changes. |
| Logs | Every device log message goes to stdout and, as a `log` message, to every connected dashboard. |
| Data sync | Dashboard sends `data_sync` listing the files it has. The device replies with a `data_file` message for each missing file, then `data_sync_complete`. See [Data](data.md#data-sync). |

Messages from the device are validated in the dashboard's main process with Zod schemas, then forwarded to the renderer over IPC channels. Unknown message types and messages that fail validation are logged and dropped. The schemas are not strict, so extra fields are ignored. One consequence: `device_info.name` is not in the schema and is discarded, so the dashboard only shows the name the user entered for the device.

## 3. Core Components

| Component | Responsibility | Reference |
| --- | --- | --- |
| Device application | Main loop, hardware access, displays, WebSocket server, Wi-Fi access point, command handling, hardware tests, simulation | [Device Architecture](device-architecture.md) |
| Session runner and trials | Running a protocol's timeline, the trial interface, statistics, implemented trials | [Sessions and Trials](sessions-and-trials.md) |
| Session storage and data sync | Session data files on the device, copying them to the dashboard | [Data](data.md) |
| Dashboard application | Electron processes, interface, device list, settings, stored files | [Dashboard Architecture](dashboard-architecture.md) |
| Protocol handling | Parsing and validation on both applications, the protocol editor | [Protocols](protocols.md) |

## 4. Infrastructure & Compute Profile

| Application | Runs on | Built with |
| --- | --- | --- |
| Device | Raspberry Pi 5 (64-bit Raspberry Pi OS Trixie or later), or macOS on Apple silicon in simulation mode | `make` and `g++`, SDL3, SDL3_ttf, SDL3_image, libgpiod 2 (Pi only), vendored IXWebSocket, spdlog, nlohmann/json |
| Dashboard | macOS (arm64, x64), Windows (x64) | Node.js, Yarn, Vite, electron-builder |

Release builds for every platform are produced by a GitHub Actions workflow when a release is published. Details are in [Building and Releasing](building-and-releasing.md).

## 5. Trade-Offs & Constraints

These are properties of the current code.

### 5.1 Hardware and Task Coverage

* `PiGpioBackend` supports only the Raspberry Pi 5. See [Device Architecture](device-architecture.md#hardware).
* Inputs are debounced in software, with a period per input in `kInputDebounce` (10 ms by default). An input change shorter than its period is ignored, and a change is reported one period after its last edge.
* If the device process is killed with `SIGKILL` or crashes, outputs keep their last value, which can leave the water valve open. `SIGINT`, `SIGTERM`, `SIGHUP`, and `Esc` shut the device down normally and switch the outputs off.
* Only training stage 1 and intervals are implemented on the device. The dashboard allows stages 1–6 in protocols, and the device rejects stages 2–6 when a session starts.
* Six of the nine protocol parameters are not used by any implemented trial. Stage 1 has no response time limit. See [Sessions and Trials](sessions-and-trials.md#implemented-trials).
* Reward volume is not calculated, so `rewardVolume`, `reward_amount`, and `TOTAL_WATER_DELIVERED` are always empty.

### 5.2 Timing

* Inputs are accepted once per frame, and the frame rate follows the first display's refresh rate, so trial logic reacts to a change in the frame after it is accepted. Recorded input times are the kernel's edge timestamps on the Pi, not frame times.
* Output pulses, including the water valve, are switched off by a background thread at their deadline, and output changes are recorded with the time the pin was set.
* Stimulus times are when the frame showing them was presented. The display's own latency is not measured.

### 5.3 Network and Security

* The WebSocket server has no authentication or encryption. On the Pi, the Wi-Fi password is the device name, which is shown on the displays.
* Every connected dashboard receives every message and can send any command. Two dashboards could start or stop sessions on the same device.
* Data files are sent whole, as JSON strings in single messages. A file that is not valid UTF-8 cannot be encoded; the device logs the error and skips it.
* Errors from `session_start` reach the dashboard only as log messages in the console. No error message type is sent.

### 5.4 State and Persistence

* Without `--name`, the device name changes on every start, and on the Pi the access point SSID and password change with it.
* Starting the access point replaces the Pi's existing Wi-Fi connection, and the access point stays up after the application exits.
* Hardware tests can run during a session. Trial start and end switch off any output a test is holding on, and test output changes are recorded in the trial's events.
* The dashboard does not save the subject, the loaded protocol, or the console contents per device. They are lost when the dashboard restarts, and the console is cleared on every reconnect.
* Data sync never overwrites or deletes files on either side, and the device keeps every session indefinitely. Free space is reported only when a dashboard connects.
* The device and dashboard validate protocols separately. A protocol edited by hand and sent by another client may pass the device's checks without meeting the dashboard's rules. See [Protocols](protocols.md#validation-differences).
