# Architecture

## Overview

Two applications:

* **Device** (`device/`, C++17, SDL3): runs on the Raspberry Pi 5 in each box. It reads the box's inputs (left lever, right lever, nose poke IR beam), drives its outputs (left and right lever lights, nose light, water valve) and up to two stimulus displays, runs sessions, and records session data to local storage. On macOS it builds in simulation mode, with the keyboard standing in for the inputs.
* **Dashboard** (`dashboard/`, Electron, React, TypeScript): connects to one or more devices over the network. It starts and stops sessions, runs hardware tests, shows live device state, logs, and session statistics, edits protocol files, and copies session data from devices.

A session runs one protocol for one subject. A protocol is a JSON file defining one stage, the trial run on repeat with an inter-trial interval after each, and the session duration.

Each box is connected by Ethernet to a dedicated lab router and reached from the dashboard computer as `<hostname>.local`. See [Network](setup-and-operation.md#network).

## Connections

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

The dashboard connects to each device as a WebSocket client. The messages, connection sequence, and protocol file format are in [shared/README.md](../shared/README.md#messages).

## Applications

| Page | Contents |
| --- | --- |
| [Device Architecture](device-architecture.md) | Device components and structure diagram, main loop, threads, timing, safety |
| [Dashboard Architecture](dashboard-architecture.md) | Dashboard processes, IPC, connections, statistics plots, stored files |

## Limitations

* The WebSocket server has no authentication or encryption. Any client that can reach the port can connect and send any command, including starting and stopping sessions.
* The device validates protocols less strictly than the dashboard. See [Protocols](protocols.md#device).
