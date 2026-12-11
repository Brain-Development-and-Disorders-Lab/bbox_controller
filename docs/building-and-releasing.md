# Building and Releasing

Building the device and the dashboard from source, running them together for development, versions, checks, and publishing a release. Installing release builds is in [Setup and Operation](setup-and-operation.md).

## Supported Platforms

| Application | Platform | Release build | Build from source |
| --- | --- | --- | --- |
| Device | Raspberry Pi 5, Raspberry Pi OS Trixie (64-bit) | Yes | [Raspberry Pi OS Trixie](#raspberry-pi-os-trixie), or [in Docker](#building-for-the-pi-in-docker) |
| Device | Raspberry Pi 5, Raspberry Pi OS Bookworm (64-bit) | Yes | [Raspberry Pi OS Bookworm](#raspberry-pi-os-bookworm), or [in Docker](#building-for-the-pi-in-docker) |
| Device | macOS on Apple silicon, simulation mode only | Yes | [macOS](#macos) |
| Dashboard | macOS (Apple silicon and Intel), Windows (x64) | Yes | [Dashboard](#dashboard) |

Other Raspberry Pi models are not supported. The device opens the Raspberry Pi 5's GPIO chip directly.

## Getting the Source

Clone the repository into the home folder. The commands below assume it is at `~/bbox_controller`.

```bash
cd ~
git clone https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller.git
```

Alternatively, download *Source code (tar.gz)* from a [release](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/releases), extract it to the home folder, and rename the extracted folder to `bbox_controller`.

## Device

### Dependencies

| Dependency | macOS | Pi, Trixie | Pi, Bookworm |
| --- | --- | --- | --- |
| C++17 compiler, `make`, `pkg-config` | Xcode Command Line Tools, Homebrew `pkg-config` | `build-essential pkg-config` | `build-essential pkg-config` |
| SDL3, SDL3_ttf | Homebrew `sdl3 sdl3_ttf` | `libsdl3-dev libsdl3-ttf-dev` | Build from source |
| libgpiod 2 with C++ bindings | Not used | `libgpiod-dev` | Build from source. Bookworm packages libgpiod 1, which is not compatible. |
| IXWebSocket, spdlog, nlohmann/json, doctest (unit tests only) | Included in `device/third_party/` | Included | Included |

### macOS

Install the Xcode Command Line Tools with `xcode-select --install` if they are not already installed, then:

```bash
brew install sdl3 sdl3_ttf pkg-config
cd ~/bbox_controller/device
make mac
./dist/mac/behavior_box_device
```

The macOS build runs in simulation mode (see [Simulation Mode](../device/README.md#simulation-mode)).

### Raspberry Pi OS Trixie

Build on the Pi:

```bash
sudo apt update
sudo apt install build-essential pkg-config libsdl3-dev libsdl3-ttf-dev libgpiod-dev
cd ~/bbox_controller/device
make pi
./dist/pi/behavior_box_device
```

The Pi must be prepared as in [Setup and Operation](setup-and-operation.md#1-prepare-the-pi) before the device runs.

### Raspberry Pi OS Bookworm

Bookworm does not package SDL3 or libgpiod 2. These steps build SDL3, SDL3_ttf, and libgpiod from source and install them to `/usr/local`. Steps 2 to 4 download and build in `~/build-deps`.

1. Install the build tools and display libraries:

   ```bash
   sudo apt update
   sudo apt install build-essential cmake git pkg-config curl \
     libdrm-dev libgbm-dev libegl-dev libgles-dev \
     libwayland-dev libxkbcommon-dev wayland-protocols libx11-dev libxext-dev libxrandr-dev
   ```

2. Build and install SDL3. SDL_ttf requires SDL 3.2.6 or later.

   ```bash
   mkdir -p ~/build-deps && cd ~/build-deps
   git clone --depth 1 --branch release-3.2.30 https://github.com/libsdl-org/SDL.git
   cmake -S SDL -B SDL/build -DCMAKE_BUILD_TYPE=Release
   cmake --build SDL/build -j4
   sudo cmake --install SDL/build
   ```

3. Build and install SDL3_ttf, which builds its own copies of FreeType and HarfBuzz:

   ```bash
   cd ~/build-deps
   git clone --depth 1 --branch release-3.2.2 https://github.com/libsdl-org/SDL_ttf.git
   (cd SDL_ttf && ./external/download.sh)
   cmake -S SDL_ttf -B SDL_ttf/build -DCMAKE_BUILD_TYPE=Release -DSDLTTF_VENDORED=ON
   cmake --build SDL_ttf/build -j4
   sudo cmake --install SDL_ttf/build
   ```

4. Build and install libgpiod 2 with its C++ bindings:

   ```bash
   cd ~/build-deps
   curl -LO https://mirrors.edge.kernel.org/pub/software/libs/libgpiod/libgpiod-2.2.1.tar.xz
   tar -xf libgpiod-2.2.1.tar.xz
   cd libgpiod-2.2.1
   ./configure --enable-bindings-cxx
   make -j4
   sudo make install
   ```

5. Refresh the library cache and check the versions:

   ```bash
   sudo ldconfig
   pkg-config --modversion sdl3 sdl3-ttf libgpiodcxx
   ```

   This prints three versions, the last starting with `2.`.

6. Build the device:

   ```bash
   cd ~/bbox_controller/device
   make pi
   ```

### Building for the Pi in Docker

Builds the Pi version on another computer with Docker. Run from `device/` with Docker running.

| Command | Image | Output | Requirements on the Pi |
| --- | --- | --- | --- |
| `make pi-trixie` | `docker/trixie.dockerfile`: Debian Trixie packages | `dist/pi-trixie/` | Runtime packages from [Setup and Operation](setup-and-operation.md#1-prepare-the-pi) |
| `make pi-bookworm` | `docker/bookworm.dockerfile`: SDL3, SDL3_ttf, and libgpiod built from source | `dist/pi-bookworm/`, with those libraries in `lib/` | None. The executable loads the libraries from `lib/` next to it. |

* Each target builds the image, then runs `make pi` in it on the mounted `device/` folder. Output files are owned by the current user.
* The first run builds the image. Later runs reuse it and compile only changed files.
* A Mac with Apple silicon builds natively. Other computers emulate 64-bit ARM, which is slower.
* Library versions in `bookworm.dockerfile` are set by the `ARG` lines at its top.

Copy the executable, `assets/`, and for Bookworm `lib/`, to one folder on the Pi. `obj/` is not needed.

### Make Targets

Run from `device/`.

| Command | Result |
| --- | --- |
| `make mac` | Builds `dist/mac/behavior_box_device`, simulation mode |
| `make pi` | Builds `dist/pi/behavior_box_device`, for the Raspberry Pi 5. Run on the Pi. |
| `make pi-trixie`, `make pi-bookworm` | Build in Docker, see [Building for the Pi in Docker](#building-for-the-pi-in-docker) |
| `make test` | Builds `dist/test/run_tests` and runs it. Needs a C++17 compiler and SDL3, not libgpiod. |
| `make clean` | Deletes `dist/` |

* Every `.cpp` file under `src/` and IXWebSocket's sources are compiled with `g++ -std=c++17 -O2 -pthread`. First-party sources also get `-Wall -Wextra`. New source files do not need adding to the makefile.
* Add `-j<N>` to build `N` files at once, for example `make -j8 mac`. For the Docker targets, set `JOBS` instead, for example `make pi-trixie JOBS=8`.
* `make test` compiles every `.cpp` file under `tests/` with the `src/` files listed in `TEST_SRCS`, linking SDL3 but not libgpiod. Arguments after the executable select tests, for example `dist/test/run_tests --test-case="*pulse*"`.
* The tests are deterministic. The test build links `tests/support/manual_time.cpp` in place of `src/timing.cpp`. With a `ManualTime` in scope, `Clock::now()` is stopped and moves only when the test advances it, and tests assert exact times. `Gpio`'s pulse thread is the only other thread. Tests wait for its observable state, such as `pulsing()`, never for a fixed time.
* `tests/support/session_harness.h` runs whole sessions with a fake GPIO backend (`tests/support/fake_gpio.h`), a `DisplayManager` with no display open, and a temporary data root. It runs 1 ms frames like the main loop, and fixes the seed so the stimulus sides repeat. The stage's trial rules are tested this way in `tests/test_stage_trial.cpp`.
* `assets/` is copied next to the executable. The device must be run from a folder containing `assets/`.
* `BUNDLE_LOCAL_LIBS=1`, set by `make pi-bookworm`, copies the executable's libraries from `/usr/local/lib` into `lib/` next to it, and sets its rpath to `$ORIGIN/lib`.
* `make pi` defines `TARGET_PI`, which selects `PiGpioBackend` and fullscreen displays, and links libgpiod's C++ bindings. `src/hardware/gpio_backend_pi.cpp` is listed in `PI_ONLY_SRCS` and left out of the macOS build.

## Dashboard

Requires Node.js and Yarn. Run from `dashboard/`:

```bash
yarn install
```

| Command | Description |
| --- | --- |
| `yarn vite:dev` | Starts the Vite development server for the interface on port 5173 |
| `yarn electron:dev` | Opens the dashboard window using the development server, with developer tools open |
| `yarn vite:build` | Builds the interface into `dist/` |
| `yarn typecheck` | Type checks `src/` and `types/` with `tsc`, using `tsconfig.json` |
| `yarn test` | Runs the tests in `tests/` with Node's built-in test runner (`node:test`). Requires Node 22.18 or later, which runs TypeScript directly. |
| `yarn electron:build` | Builds the interface and packages the application with electron-builder into `release/` |

During development, run `yarn vite:dev` and `yarn electron:dev` in separate terminals. The interface reloads when files in `src/` change. Changes to `main.js` or `preload.js` require restarting `yarn electron:dev`.

## Running Both Locally

The device in simulation mode and the dashboard run on one Mac.

1. Build and start the device: `cd ~/bbox_controller/device && make mac && ./dist/mac/behavior_box_device`.
2. In a second terminal: `cd ~/bbox_controller/dashboard && yarn install && yarn vite:dev`.
3. In a third terminal: `cd ~/bbox_controller/dashboard && yarn electron:dev`.
4. In the dashboard, click *Add Device*, keep the address `localhost` and port `8765`, and click *Add*, then *Connect*. To run a macOS release build instead, see [Simulation Mode](../device/README.md#simulation-mode).

## Versions

Both versions must be updated for each release and equal the release tag without the leading `v`.

| Application | Set in | Used |
| --- | --- | --- |
| Device | `kDeviceVersion` in `device/src/version.h` | Logged at startup, sent in `device_info`, recorded as `DEVICE_VERSION` in each session |
| Dashboard | `version` in `dashboard/package.json` | Shown below the device list, sent in `session_start`, recorded as `DASHBOARD_VERSION` in each session, saved as `dashboard_version` in protocol files |

A session runs only when the dashboard and device versions are equal. The dashboard disables *Start Session* when they differ, and the device rejects a `session_start` from a dashboard with a different version, or one that sends no version (v1.4.0 and earlier).

The dashboard checks GitHub for the latest release at startup and every 6 hours. See [Dashboard Architecture](dashboard-architecture.md#versions).

### Commit

Each build also contains the commit it was built from, set by the `BBOX_COMMIT` environment variable. The release workflow sets it to the release's commit. Other builds use `development`. The commit is recorded with each session and is not shown.

| Application | Set by | Used |
| --- | --- | --- |
| Device | `BBOX_COMMIT` make variable or environment variable, compiled in as `kDeviceCommit` | Recorded as `DEVICE_COMMIT` in each session |
| Dashboard | `BBOX_COMMIT` environment variable, read by `vite.config.js` | Sent in `session_start`, recorded as `DASHBOARD_COMMIT` in each session |

For example, `make mac BBOX_COMMIT=<sha>` or `BBOX_COMMIT=<sha> yarn electron:build`. The device's objects are not rebuilt when only `BBOX_COMMIT` changes, so run `make clean` first.

## Checks

`.github/workflows/checks.yml` runs on every pull request and on each push to `main`:

| Job | Steps |
| --- | --- |
| Dashboard | `yarn typecheck` and `yarn vite:build` on `ubuntu-latest` with Node 22 |
| Device (macOS) | `make test` and `make mac` on `macos-latest` |
| Device (Raspberry Pi) | `make test` and `make pi` in a `debian:trixie` container on `ubuntu-24.04-arm` |

## Publishing a Release

1. Set the same version in `device/src/version.h` and `dashboard/package.json`, and merge to `main`.
2. Publish a GitHub release with the tag `v<version>`, for example `v1.4.0`.

Publishing runs `.github/workflows/release.yml`:

1. Fails unless the release tag (without the leading `v`) equals both the dashboard and device versions.
2. Builds the dashboard on `macos-latest` (DMG, arm64 and x64) and `windows-latest` (NSIS installer, x64), with Node 22 and without code signing.
   The dashboard and device builds contain the release's commit (`BBOX_COMMIT`, see [Commit](#commit)).
3. Builds the device and runs its unit tests (`make test`) on `macos-latest` (`make mac`), and on `ubuntu-24.04-arm` for Trixie and Bookworm (`make pi-trixie` and `make pi-bookworm`, with the tests run in the same Docker image). A failing test stops that platform's package. Each is packaged as a `.tar.gz` containing the executable, `assets/`, the device README, and the licenses of the third-party code in the executable (doctest is excluded). The Bookworm package also contains `lib/`, with SDL3, SDL3_ttf, and libgpiod, and their licenses. The macOS and Trixie packages do not include SDL or libgpiod.
4. Generates `SHA256SUMS.txt` and attaches all files to the release.

The attached files are listed in the [top-level README](../README.md#getting-started).
