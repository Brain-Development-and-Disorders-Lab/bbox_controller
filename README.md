# Behavior Box Controller

Software for running behavioral training sessions on a behavior box. A Raspberry Pi in each box runs the device application, which reads the levers and nose poke, drives the lights, water valve, and stimulus displays, and records session data. The dashboard is a desktop application that connects to one or more devices over the network to run sessions, test hardware, and copy data.

![The dashboard connected to a simulated device, with a session running. The left panel lists devices and shows the selected device's information. The right panel shows session controls, input status, hardware tests, session statistics, and the device's console log.](dashboard.png)

## Status

Version 1.4.0, pre-deployment. The current limitations are:

* GPIO on the Raspberry Pi has not yet been tested against a behavior box, so the input and output polarity may need adjusting. See [device/README.md](device/README.md#gpio).
* Only training stage 1 and intervals are implemented on the device. The dashboard lists stages 1 to 6, and a session using stages 2 to 6 is rejected when it starts.
* The connection between the dashboard and devices has no authentication or encryption.

The full list is in [docs/architecture.md](docs/architecture.md#5-trade-offs--constraints).

## Features

* **Sessions:** start and stop sessions for a subject from the dashboard, with live trial counts, presses, nose pokes, rewards, and timers.
* **Protocols:** create, edit, check, and load protocol files, each a timeline of training stages and intervals with timing parameters.
* **Hardware tests:** test the water valve, lever lights, nose light, displays, levers, and nose poke from the dashboard.
* **Monitoring:** live input and output state and the device's log for each connected device.
* **Data:** each session is recorded on the device in the International Brain Laboratory (IBL) folder layout and trials table format, and copied to the dashboard computer with *Sync Data*.
* **Simulation:** on macOS the device runs with the keyboard in place of the box's inputs, so the software can be used without a behavior box.

## Installation

Ready-to-use builds are attached to each [release](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/releases):

| Download | Platform |
| --- | --- |
| `bbox-dashboard-<version>-mac-arm64.dmg` | Dashboard on Macs with Apple silicon (M1 or later) |
| `bbox-dashboard-<version>-mac-x64.dmg` | Dashboard on Macs with Intel processors |
| `bbox-dashboard-<version>-win-x64.exe` | Dashboard on Windows |
| `bbox-device-<version>-pi-arm64.tar.gz` | Device on a behavior box's Raspberry Pi 5, running 64-bit Raspberry Pi OS Trixie or later |
| `bbox-device-<version>-mac-arm64.tar.gz` | Device in simulation mode on Macs with Apple silicon |

`SHA256SUMS.txt` in each release lists the checksum of every file.

**Dashboard on macOS:** open the `.dmg` and drag *Behavior Box Dashboard* into *Applications*. The builds are not signed, so macOS blocks the app the first time it is opened. Open *System Settings*, go to *Privacy & Security*, and click *Open Anyway*. If macOS instead says the app is damaged, run `xattr -cr "/Applications/Behavior Box Dashboard.app"` in Terminal, then open it again.

**Dashboard on Windows:** run the `.exe` installer. If Windows shows *Windows protected your PC*, click *More info*, then *Run anyway*.

**Device on the Raspberry Pi:** install the SDL and libgpiod libraries, then extract and run the device:

```bash
sudo apt install libsdl3-0 libsdl3-ttf0 libgpiod3
tar -xzf bbox-device-<version>-pi-arm64.tar.gz
cd bbox-device-<version>-pi-arm64
./behavior_box_device
```

On startup the Pi switches its Wi-Fi to an access point named after the device, replacing any network it was connected to. See [device/README.md](device/README.md#raspberry-pi) for setting the device's name and connecting to it.

**Device on macOS:** install SDL with [Homebrew](https://brew.sh) using `brew install sdl3 sdl3_ttf`, then extract the `.tar.gz` and run `./behavior_box_device` from the extracted folder.

## Usage

1. Start the device. Its displays show its name and network address.
2. In the dashboard, click *Add Device*, enter the address and port (default `8765`), and click *Connect*.
3. Enter a subject, choose or create a protocol, and click *Start Session*.
4. When the session ends, click *Sync Data* to copy the session files to the dashboard computer.

The full setup for a behavior box is in [docs/deployment.md](docs/deployment.md). Dashboard details are in [dashboard/README.md](dashboard/README.md#using-the-dashboard).

## Development

### Requirements

| Application | Requirements |
| --- | --- |
| Device | A C++17 compiler, `make`, `pkg-config`, SDL3, SDL3_ttf, and on the Pi libgpiod 2. Other libraries are included in `device/third_party/`. |
| Dashboard | Node.js and Yarn |

### Running Locally

Both applications can run on one Mac, with the device in simulation mode.

1. Build and start the device:

   ```bash
   cd device
   make mac
   ./dist/mac/behavior_box_device
   ```

2. In another terminal, start the dashboard's development server:

   ```bash
   cd dashboard
   yarn install
   yarn vite:dev
   ```

3. In a third terminal, open the dashboard window:

   ```bash
   cd dashboard
   yarn electron:dev
   ```

4. In the dashboard, click *Add Device*, keep the default address `localhost` and port `8765`, and click *Connect*.

### Repository Structure

```text
bbox_controller/
├── dashboard/   Electron desktop application (React, TypeScript)
├── device/      Device application (C++17, SDL3)
├── docs/        Reference documentation
└── shared/      Message definitions and example protocol files used by both
```

## Documentation

| Document | Contents |
| --- | --- |
| [docs/deployment.md](docs/deployment.md) | Setting up and operating a behavior box: Pi setup, installation, hardware checks, sessions, data |
| [docs/](docs/README.md) | Reference documentation: architecture, device, dashboard, sessions, protocols, data, build and release |
| [device/README.md](device/README.md) | Building, running, and extending the device |
| [dashboard/README.md](dashboard/README.md) | Running, using, and extending the dashboard |
| [device/src/session/trials/README.md](device/src/session/trials/README.md) | Implementing new training stages and trial types |
| [shared/README.md](shared/README.md) | WebSocket messages and the protocol file format |

## Data

Each device stores session data under `~/bbox_data`:

```text
~/bbox_data/Subjects/<subject>/<yyyy-mm-dd>/<NNN>/
├── raw_task_data_00/
│   ├── _bbox_taskData.raw.jsonable      One JSON object per trial
│   ├── _bbox_taskSettings.raw.json      Session settings and totals
│   └── _bbox_taskProtocol.raw.json      The protocol file as it was run
└── alf/
    └── _ibl_trials.table.csv            One row per trial, IBL trials columns
```

`<NNN>` is the session number for that subject and day, starting at `001`. *Sync Data* copies new files into the same layout on the dashboard computer and never overwrites existing files. The contents of each file are described in [docs/data.md](docs/data.md).

## Versions and Releases

The device version is set by `kDeviceVersion` in [device/src/version.h](device/src/version.h), and the dashboard version by `version` in [dashboard/package.json](dashboard/package.json). Both must match the release tag, for example `v1.4.0`. Publishing a GitHub release builds every download listed under [Installation](#installation) and attaches it to the release. See [docs/build-and-release.md](docs/build-and-release.md).

## Issues and Feedback

Report bugs with the [bug report template](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/issues/new?template=bug_report.md). For other code-related issues and feedback, contact **Henry Burgess** <henry.burgess@wustl.edu>.

## Citation

If you use this software, cite it using the details in [CITATION.cff](CITATION.cff). GitHub shows a formatted citation under *Cite this repository* on the repository page.

## License

[![Creative Commons License](https://i.creativecommons.org/l/by-nc-sa/4.0/88x31.png)](http://creativecommons.org/licenses/by-nc-sa/4.0/)

This work is licensed under a [Creative Commons Attribution-NonCommercial-ShareAlike 4.0 International License](http://creativecommons.org/licenses/by-nc-sa/4.0/). The device includes third-party libraries under their own licenses, in [device/third_party/](device/third_party/).
