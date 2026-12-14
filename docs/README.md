# Documentation

## Setup and Operation

| Page | Contents |
| --- | --- |
| [Setup and Operation](setup-and-operation.md) | Preparing a Raspberry Pi 5, installing, wiring, hardware checks, running sessions, copying data, problems |
| [dashboard/README.md](../dashboard/README.md#using-the-dashboard) | Dashboard controls, how a session ends, notifications, troubleshooting |
| [Dashboard Workflows](dashboard-workflows.md) | Adding a device, configuring the displays, and creating a stage, with screenshots |
| [Statistics Plots](statistics-plots.md) | Each plot in the dashboard's Statistics dialog and how it is calculated |
| [Data](data.md) | Session data files, where they are stored, and data sync |
| [device/README.md](../device/README.md) | Device command line, simulation mode, device messages |

## Building and Developing

| Page | Contents |
| --- | --- |
| [Building and Releasing](building-and-releasing.md) | Platforms, building the device and dashboard, versions, checks, releases |
| [device/README.md](../device/README.md#source-layout) | Device source layout and extension points |
| [dashboard/README.md](../dashboard/README.md#source-layout) | Dashboard source layout and extension points |
| [Trials](../device/src/session/trials/README.md) | Adding stage settings and trial types |

## Reference

| Page | Contents |
| --- | --- |
| [Architecture](architecture.md) | The two applications, how they connect, limitations |
| [Device Architecture](device-architecture.md) | Device components and structure diagram, main loop, threads, timing, safety |
| [Dashboard Architecture](dashboard-architecture.md) | Dashboard processes, IPC, connections, statistics measures, data sync, stored files |
| [Sessions and Trials](sessions-and-trials.md) | Session lifecycle, statistics counters, implemented trials |
| [Stimuli](stimuli.md) | Display settings, gratings, the display test |
| [Protocols](protocols.md) | Protocol validation, loading, editing, and saving |
| [shared/README.md](../shared/README.md) | WebSocket messages and the protocol file format |
