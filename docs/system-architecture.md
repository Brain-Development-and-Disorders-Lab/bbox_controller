# System Architecture

## Overview

The software runs behavioral training sessions on a behavior box. It has two applications:

* **Device** (`device/`, C++17, SDL3): runs on the Raspberry Pi in each box. It reads the box's inputs (left lever, right lever, nose poke IR beam), drives its outputs (left and right lever lights, nose light, water valve) and up to two stimulus displays, runs sessions, and records session data to local storage. On macOS it builds in simulation mode, with the keyboard standing in for the inputs.
* **Dashboard** (`dashboard/`, Electron, React, TypeScript): a desktop application that connects to one or more devices over the network. It starts and stops sessions, runs hardware tests, shows live device state and logs, creates and edits protocol files, and copies session data from devices.

A session runs one protocol for one subject. A protocol is a JSON file defining a timeline of training trials and intervals, plus the timing parameters the trials use.

## System Context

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

The dashboard connects to each device as a WebSocket client. The messages, connection sequence, and protocol file format are in [shared/README.md](../shared/README.md#messages).

## Components

| Component | Responsibility | Reference |
| --- | --- | --- |
| Device application | Main loop, hardware access, displays, WebSocket server, Wi-Fi access point, command handling, hardware tests, simulation | [Device Architecture](device-architecture.md) |
| Session runner and trials | Running a protocol's timeline, statistics, implemented trials | [Sessions and Trials](sessions-and-trials.md) |
| Session storage and data sync | Session data files on the device, copying them to the dashboard | [Data](data.md) |
| Dashboard application | Electron processes, interface, device list, settings, stored files | [Dashboard Architecture](dashboard-architecture.md) |
| Protocol handling | Parsing and validation on both applications, the protocol editor | [Protocols](protocols.md) |

Supported platforms, build tools, and releases are in [Building and Releasing](building-and-releasing.md).

## Limitations

* The WebSocket server has no authentication or encryption. Any client that can reach the port can connect and send any command, including starting and stopping sessions.
* The device and dashboard validate protocols separately. See [Validation Differences](protocols.md#validation-differences).
* Training stages and parameters that are not implemented are listed in [Implemented Trials](sessions-and-trials.md#implemented-trials).
