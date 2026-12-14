| Page | Contents |
| --- | --- |
| [Installation](Installation) | Preparing a Raspberry Pi 5, installing the device and dashboard, wiring, the lab network, updating |
| [Dashboard](Dashboard) | Adding and connecting devices, display settings, hardware tests, protocols, running sessions, statistics plots, copying data, troubleshooting, and the dashboard's architecture |
| [Device](Device) | Starting and quitting the device, the stimuli it shows, simulation mode, troubleshooting, and the device's architecture |
| [Session Data](Session-Data) | Where session data is stored, and every file and field |
| [Building and Releasing](Building-and-Releasing) | Platforms, building the device and dashboard, versions, checks, releases |

Source layout and extension points are in [device/README.md](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/blob/main/device/README.md), [dashboard/README.md](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/blob/main/dashboard/README.md), and [Trials](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/blob/main/device/src/session/trials/README.md). The messages between the applications are in [shared/README.md](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/blob/main/shared/README.md).

## Overview

The software is two applications:

* **Device** (`device/`, C++17, SDL3): runs on the Raspberry Pi 5 in each box. It reads the box's inputs (left lever, right lever, nose poke IR beam), drives its outputs (left and right lever lights, nose light, water valve) and up to two stimulus displays, runs sessions, and records session data to local storage. On macOS it runs in simulation mode, with the keyboard standing in for the inputs.
* **Dashboard** (`dashboard/`, Electron, React, TypeScript): connects to one or more devices over the network. It starts and stops sessions, runs hardware tests, shows live device state, logs, and session statistics, edits protocol files, and copies session data from devices.

A session runs one protocol for one subject. A protocol defines one stage, the trial run on repeat with an inter-trial interval after each, and the session duration.

Each box is connected by Ethernet to a dedicated lab router and reached from the dashboard computer as `<hostname>.local` (see [Network](Installation#network)).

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
  M <-- "ws://host:8765, JSON text frames" --> S
```

The dashboard connects to each device as a WebSocket client.

### Limitations

* The connection between the dashboard and the device has no authentication or encryption. Any computer that can reach the device's port can connect and send any command, including starting and stopping sessions.
* The device validates protocols less strictly than the dashboard (see [Protocol Parsing](Device#protocol-parsing)).

## Reporting a Bug

Report bugs with the [bug report template](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/issues/new?template=bug_report.md). Include the lines from the *Console*, the protocol file, and the session folder if the problem involves a session.
