# Documentation

Reference documentation for the Behavior Box Controller. It describes what the software currently does, as implemented in the source. Setting up and operating a behavior box is covered in [Deployment](deployment.md). Development setup is in the component READMEs.

| Page | Contents |
| --- | --- |
| [Deployment](deployment.md) | Setting up a Raspberry Pi 5 and dashboard computer, checking the hardware, running sessions, copying data, updating |
| [Architecture](architecture.md) | Purpose, system context, data flow between the applications, and current constraints |
| [Device](device.md) | Device application: startup, main loop, hardware, displays, networking, commands, hardware tests, simulation |
| [Dashboard](dashboard.md) | Dashboard application: process structure, interface, device management, stored files |
| [Sessions and Trials](sessions.md) | How sessions run on the device, the trial interface, statistics, and the implemented trials |
| [Protocols](protocols.md) | Protocol file handling on both applications: parsing, validation, editing, saving |
| [Data](data.md) | Session data files on the device and data sync to the dashboard |
| [Build and Release](build-and-release.md) | Platforms, build systems, dependencies, and the release pipeline |

## Related

| Document | Contents |
| --- | --- |
| [README.md](../README.md) | Project overview, getting started, release downloads |
| [shared/README.md](../shared/README.md) | WebSocket message reference and protocol file format |
| [dashboard/README.md](../dashboard/README.md) | Running and extending the dashboard |
| [device/README.md](../device/README.md) | Building, running, and extending the device |
| [device/src/session/trials/README.md](../device/src/session/trials/README.md) | Implementing new trials |
