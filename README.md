# Behavior Box Controller

Software for running behavioral training sessions on a behavior box. A Raspberry Pi in each box runs the device application, which reads the levers and nose poke, drives the lights, water valve, and stimulus displays, and records session data. The dashboard is a desktop application that connects to one or more devices over the network to run sessions, test hardware, and copy data.

![The dashboard connected to a simulated device, with a session running. The left panel lists devices and shows the selected device's information. The right panel shows session controls, input status, hardware tests, session statistics, and the device's console log.](dashboard.png)

## Status

Version 1.4.0, pre-deployment. The current limitations are:

* GPIO on the Raspberry Pi has not yet been tested against a behavior box, so the input and output polarity may need adjusting. See [docs/setup-and-operation.md](docs/setup-and-operation.md#wiring).
* Only training stage 1 and intervals are implemented on the device. The dashboard lists stages 1 to 6, and a session using stages 2 to 6 is rejected when it starts.
* The connection between the dashboard and devices has no authentication or encryption.

The full list is in [docs/system-architecture.md](docs/system-architecture.md#5-trade-offs--constraints).

## Features

* **Sessions:** start and stop sessions for a subject from the dashboard, with live trial counts, presses, nose pokes, rewards, and timers.
* **Protocols:** create, edit, check, and load protocol files, each a timeline of training stages and intervals with timing parameters.
* **Hardware tests:** test the water valve, lever lights, nose light, displays, levers, and nose poke from the dashboard.
* **Monitoring:** live input and output state and the device's log for each connected device.
* **Data:** each session is recorded on the device in the International Brain Laboratory (IBL) folder layout and trials table format, and copied to the dashboard computer with *Sync Data*.
* **Simulation:** on macOS the device runs with the keyboard in place of the box's inputs, so the software can be used without a behavior box.

## Getting Started

| To | Read |
| --- | --- |
| Set up a behavior box and run sessions | [docs/setup-and-operation.md](docs/setup-and-operation.md) |
| Use the dashboard | [dashboard/README.md](dashboard/README.md#using-the-dashboard) |
| Try the software on a Mac without a behavior box | [Simulation mode](device/README.md#simulation-mode) |
| Build the device or dashboard from source | [docs/building-and-releasing.md](docs/building-and-releasing.md) |
| Understand how the software works | [docs/](docs/README.md#reference) |

Ready-to-use builds are attached to each [release](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/releases):

| Download | Platform |
| --- | --- |
| `bbox-dashboard-<version>-mac-arm64.dmg` | Dashboard on Macs with Apple silicon (M1 or later) |
| `bbox-dashboard-<version>-mac-x64.dmg` | Dashboard on Macs with Intel processors |
| `bbox-dashboard-<version>-win-x64.exe` | Dashboard on Windows |
| `bbox-device-<version>-pi-arm64.tar.gz` | Device on a behavior box's Raspberry Pi 5, running 64-bit Raspberry Pi OS Trixie or later |
| `bbox-device-<version>-mac-arm64.tar.gz` | Device in simulation mode on Macs with Apple silicon |

`SHA256SUMS.txt` in each release lists the checksum of every file.

## Repository Structure

```text
bbox_controller/
├── dashboard/   Electron desktop application (React, TypeScript)
├── device/      Device application (C++17, SDL3)
├── docs/        Setup, build, and reference documentation
└── shared/      Message definitions and example protocol files used by both
```

## Documentation

The full index is in [docs/README.md](docs/README.md).

| Document | Contents |
| --- | --- |
| [docs/setup-and-operation.md](docs/setup-and-operation.md) | Setting up and operating a behavior box |
| [docs/building-and-releasing.md](docs/building-and-releasing.md) | Building from source on each platform, publishing releases |
| [device/README.md](device/README.md) | Running and extending the device |
| [dashboard/README.md](dashboard/README.md) | Using and extending the dashboard |
| [docs/data.md](docs/data.md) | Session data files |
| [shared/README.md](shared/README.md) | WebSocket messages and the protocol file format |

## Versions and Releases

The device version is set by `kDeviceVersion` in [device/src/version.h](device/src/version.h), and the dashboard version by `version` in [dashboard/package.json](dashboard/package.json). Both must match the release tag, for example `v1.4.0`. Publishing a GitHub release builds every download listed under [Getting Started](#getting-started) and attaches it to the release. See [docs/building-and-releasing.md](docs/building-and-releasing.md).

## Issues and Feedback

Report bugs with the [bug report template](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/issues/new?template=bug_report.md). For other code-related issues and feedback, contact **Henry Burgess** <henry.burgess@wustl.edu>.

## Citation

If you use this software, cite it using the details in [CITATION.cff](CITATION.cff). GitHub shows a formatted citation under *Cite this repository* on the repository page.

## License

[![Creative Commons License](https://i.creativecommons.org/l/by-nc-sa/4.0/88x31.png)](http://creativecommons.org/licenses/by-nc-sa/4.0/)

This work is licensed under a [Creative Commons Attribution-NonCommercial-ShareAlike 4.0 International License](http://creativecommons.org/licenses/by-nc-sa/4.0/). The device includes third-party libraries under their own licenses, in [device/third_party/](device/third_party/).
