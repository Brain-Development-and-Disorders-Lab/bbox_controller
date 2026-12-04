# Documentation

Documentation for the Behavior Box Controller, grouped by task.

## Setting Up and Running a Behavior Box

| Page | Contents |
| --- | --- |
| [Setup and Operation](setup-and-operation.md) | Preparing a Raspberry Pi 5, installing the device and dashboard, wiring, checking the hardware, running sessions, copying data, updating, common problems |
| [dashboard/README.md](../dashboard/README.md) | Using the dashboard: devices, connecting, sessions, protocols, data sync, settings |
| [device/README.md](../device/README.md) | Device command-line options, simulation mode, log messages |

## Building and Developing

| Page | Contents |
| --- | --- |
| [Building and Releasing](building-and-releasing.md) | Building the device on macOS, Raspberry Pi OS Trixie, and Raspberry Pi OS Bookworm, or for the Pi in Docker. Building the dashboard, running both locally, versions, publishing a release. |
| [device/README.md](../device/README.md#extending-the-device) | Device source layout and extending the device |
| [dashboard/README.md](../dashboard/README.md#extending-the-dashboard) | Dashboard source layout and extending the dashboard |
| [device/src/session/trials/README.md](../device/src/session/trials/README.md) | Implementing new training stages and trial types |

## Reference

These pages describe what the software currently does, as implemented in the source.

| Page | Contents |
| --- | --- |
| [System Architecture](system-architecture.md) | Purpose, system context, data flow between the applications, current constraints |
| [Device Architecture](device-architecture.md) | Device startup, main loop, threads, GPIO, displays, networking, commands, hardware tests, simulation |
| [Dashboard Architecture](dashboard-architecture.md) | Dashboard processes, IPC, interface, device management, stored files |
| [Sessions and Trials](sessions-and-trials.md) | How sessions run on the device, the trial interface, statistics, implemented trials |
| [Protocols](protocols.md) | Protocol parsing, validation, editing, and saving on both applications |
| [Data](data.md) | Session data files on the device, and data sync to the dashboard |
| [shared/README.md](../shared/README.md) | WebSocket message reference and protocol file format |
