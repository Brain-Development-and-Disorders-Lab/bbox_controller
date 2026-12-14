# Behavior Box Controller

Software for running behavioral training sessions on a behavior box. A Raspberry Pi 5 in each box runs the device application, which reads the levers and nose poke, drives the lights, water valve, and stimulus displays, and records session data. The dashboard is a desktop application that connects to one or more devices over the network to run sessions, test hardware, view session statistics, and copy data. Each box is connected by Ethernet to a dedicated lab router and reached as `<hostname>.local`.

![The dashboard connected to a device after an example session. The left panel lists devices and shows the selected device's information. The right panel shows session controls, input status, hardware tests, session statistics, and the device's console log.](docs/images/dashboard/main.png)

![The Statistics dialog over the dashboard for an example session, showing the Accuracy by Trial, Averaged Accuracy, Reaction Time by Trial, and Averaged Reaction Time plots.](docs/images/dashboard/statistics-window.png)

## Status

Version 1.4.0. Limitations are listed in [Limitations](docs/README.md#limitations). The connection between the dashboard and devices has no authentication or encryption.

## Features

* **Sessions:** start and stop sessions for a subject from the dashboard, with the live trial count, active trial, timers, and input state.
* **Statistics:** a live dialog with eight plots of accuracy, reaction time, trial outcomes, trial rate and rewards, licks, and lever presses.
* **Protocols:** create, edit, check, and load protocol files, each defining one stage (stimulus, correct response, reward, error timeout, and timing) run on repeat, built from presets of the five training stages.
* **Hardware tests:** test the water valve, lever lights, nose light, displays, levers, and nose poke from the dashboard.
* **Monitoring:** live input and output state and the device's log for each connected device.
* **Data:** each session is recorded on the device in the International Brain Laboratory (IBL) folder layout and trials table format, and copied to the dashboard computer with *Sync Data*.
* **Simulation:** on macOS the device runs with the keyboard in place of the box's inputs. The software can be used without a behavior box.

## Getting Started

| To | Read |
| --- | --- |
| Set up a behavior box and the dashboard | [Installation](docs/installation.md) |
| Add and connect devices | [Dashboard](docs/dashboard.md) |
| Create a protocol | [Protocols](docs/dashboard.md#protocols) |
| Run a session | [Running a Session](docs/dashboard.md#running-a-session) |
| Find and read the session data | [Session Data](docs/session-data.md) |
| Try the software on a Mac without a behavior box | [Simulation Mode](docs/device.md#simulation-mode) |
| Fix a problem | [Troubleshooting](docs/dashboard.md#troubleshooting) |
| Build the device or dashboard from source | [Building and Releasing](docs/building-and-releasing.md) |

Every page is listed in the [documentation index](docs/README.md).

Ready-to-use builds are attached to each [release](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/releases):

| Download | Platform |
| --- | --- |
| `bbox-dashboard-<version>-mac-arm64.dmg` | Dashboard on Macs with Apple silicon |
| `bbox-dashboard-<version>-mac-x64.dmg` | Dashboard on Macs with Intel processors |
| `bbox-dashboard-<version>-win-x64.exe` | Dashboard on Windows |
| `bbox-device-<version>-pi-trixie-arm64.tar.gz` | Device on a behavior box's Raspberry Pi 5, running 64-bit Raspberry Pi OS Trixie |
| `bbox-device-<version>-pi-bookworm-arm64.tar.gz` | Device on a behavior box's Raspberry Pi 5, running 64-bit Raspberry Pi OS Bookworm |
| `bbox-device-<version>-mac-arm64.tar.gz` | Device in simulation mode on Macs with Apple silicon |

`SHA256SUMS.txt` in each release lists the checksum of every file.

## Repository Structure

```text
bbox_controller/
├── dashboard/   Electron desktop application (React, TypeScript)
├── device/      Device application (C++17, SDL3)
├── docs/        User and development documentation
└── shared/      Message definitions and example protocols used by both
```

## Documentation

The index is in [docs/README.md](docs/README.md). Versions and releases are in [Building and Releasing](docs/building-and-releasing.md#versions).

## Issues and Feedback

Report bugs with the [bug report template](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/issues/new?template=bug_report.md). For other code-related issues and feedback, contact **Henry Burgess** <henry.burgess@wustl.edu>.

## Citation

If you use this software, cite it using the details in [CITATION.cff](CITATION.cff). GitHub shows a formatted citation under *Cite this repository* on the repository page.

## License

[![Creative Commons License](https://i.creativecommons.org/l/by-nc-sa/4.0/88x31.png)](http://creativecommons.org/licenses/by-nc-sa/4.0/)

This work is licensed under a [Creative Commons Attribution-NonCommercial-ShareAlike 4.0 International License](http://creativecommons.org/licenses/by-nc-sa/4.0/). The device includes third-party libraries under their own licenses, in [device/third_party/](device/third_party/).
