# Documentation

Documentation for the Behavior Box Controller, grouped by task.

## Setting Up and Running a Behavior Box

| Page | Contents |
| --- | --- |
| [Setup and Operation](setup-and-operation.md) | Preparing a Raspberry Pi 5, installing, wiring, checking the hardware, running sessions, copying data, problems |
| [dashboard/README.md](../dashboard/README.md) | Using the dashboard |
| [device/README.md](../device/README.md) | Device command-line options, simulation mode, troubleshooting |

## Building and Developing

| Page | Contents |
| --- | --- |
| [Building and Releasing](building-and-releasing.md) | Building the device and dashboard, make targets, versions, releases |
| [device/README.md](../device/README.md#extending-the-device) | Device source layout and extending the device |
| [dashboard/README.md](../dashboard/README.md#extending-the-dashboard) | Dashboard source layout and extending the dashboard |
| [device/src/session/trials/README.md](../device/src/session/trials/README.md) | Adding training stages and trial types |

## Reference

| Page | Contents |
| --- | --- |
| [System Architecture](system-architecture.md) | The two applications, how they connect, limitations |
| [Device Architecture](device-architecture.md) | Device components, main loop, threads, timing, safety behavior |
| [Dashboard Architecture](dashboard-architecture.md) | Dashboard processes, IPC, interface, device management, stored files |
| [Sessions and Trials](sessions-and-trials.md) | Session lifecycle, statistics, implemented trials |
| [Stimuli](stimuli.md) | Grating stimuli, display settings, the display test |
| [Protocols](protocols.md) | Protocol parsing, validation, editing, and saving on both applications |
| [Data](data.md) | Session data files and data sync |
| [shared/README.md](../shared/README.md) | WebSocket messages and the protocol file format |
