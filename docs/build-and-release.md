# Build and Release

* **Last Updated:** December 1, 2026
* **Versions Covered:** Dashboard 1.4.0, Device 1.4.0

Platforms, build systems, and the release pipeline. Step-by-step setup is in [device/README.md](../device/README.md) and [dashboard/README.md](../dashboard/README.md).

## Platforms

| Application | Platform | Notes |
| --- | --- | --- |
| Device | Raspberry Pi 5, 64-bit Raspberry Pi OS Trixie or later (release builds) | Requires SDL3, SDL3_ttf, and libgpiod 2 shared libraries (`libgpiod3` package). The user must be able to open `/dev/gpiochip0` (the `gpio` group). The access point requires NetworkManager (`nmcli`) and permission to manage connections. |
| Device | macOS on Apple silicon (release builds) | Simulation mode only |
| Dashboard | macOS (arm64, x64), Windows (x64) | Unsigned builds |

## Device Build

* Built with `make` and `g++` (`-std=c++17 -pthread`). Every `.cpp` under `src/` and IXWebSocket's sources are compiled.
* `make pi` adds `-DTARGET_PI`, which selects `PiGpio`, fullscreen displays, and the access point, and links libgpiod's C++ bindings (`pkg-config libgpiodcxx`). `src/hardware/pi_gpio.cpp` compiles to nothing without `TARGET_PI`. `make mac` builds the simulation.
* Output goes to `dist/mac/` or `dist/pi/`, with `assets/` copied next to the executable. Object files are kept per target.
* Vendored in `third_party/`: IXWebSocket, spdlog, nlohmann/json.
* System libraries: SDL3 and SDL3_ttf, and libgpiod 2 for the Pi, located with `pkg-config`.

## Dashboard Build

* Node.js and Yarn.
* Vite builds the renderer into `dist/` (`yarn vite:build`). electron-builder packages the application into `release/` (`yarn electron:build`).
* Runtime dependencies: Electron, React 19, Blueprint 6 (`core`, `select`, `table`), Zod 4, `ws`, lodash, consola.

## Versions

| Application | Set in | Used |
| --- | --- | --- |
| Device | `kDeviceVersion` in `device/src/version.h` | Logged at startup, sent in `device_info` |
| Dashboard | `version` in `dashboard/package.json` | Window title, saved as `dashboard_version` in protocol files |

## Release Pipeline

`.github/workflows/release.yml` runs when a GitHub release is published.

1. Fails unless the release tag (without the leading `v`) equals both the dashboard and device versions.
2. Builds the dashboard on `macos-latest` (DMG, arm64 and x64) and `windows-latest` (NSIS installer, x64), with Node 22 and without code signing.
3. Builds the device on `macos-latest` (`make mac`) and in a `debian:trixie` container on `ubuntu-24.04-arm` (`make pi`, with `libgpiod-dev` installed). Each is packaged as a `.tar.gz` containing the executable, `assets/`, the device README, and the third-party licenses. SDL and libgpiod are not included.
4. Generates `SHA256SUMS.txt` and attaches all files to the release.

| Artifact | Platform |
| --- | --- |
| `bbox-dashboard-<version>-mac-arm64.dmg` | Dashboard, macOS Apple silicon |
| `bbox-dashboard-<version>-mac-x64.dmg` | Dashboard, macOS Intel |
| `bbox-dashboard-<version>-win-x64.exe` | Dashboard, Windows |
| `bbox-device-<version>-pi-arm64.tar.gz` | Device, Raspberry Pi |
| `bbox-device-<version>-mac-arm64.tar.gz` | Device, macOS simulation |
