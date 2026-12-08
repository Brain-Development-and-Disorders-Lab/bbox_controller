# Building and Releasing

* **Last Updated:** December 1, 2026
* **Versions Covered:** Dashboard 1.4.0, Device 1.4.0

How to build the device and the dashboard from source, run them together for development, and publish a release. Installing release builds on a behavior box is covered in [Setup and Operation](setup-and-operation.md).

## Supported Platforms

| Application | Platform | Release build | Build from source |
| --- | --- | --- | --- |
| Device | Raspberry Pi 5, Raspberry Pi OS Trixie (64-bit) or later | Yes | [Raspberry Pi OS Trixie](#raspberry-pi-os-trixie), or [in Docker](#building-for-the-pi-in-docker) |
| Device | Raspberry Pi 5, Raspberry Pi OS Bookworm (64-bit) | No | [Raspberry Pi OS Bookworm](#raspberry-pi-os-bookworm), or [in Docker](#building-for-the-pi-in-docker) |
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
| SDL3, SDL3_ttf, SDL3_image | Homebrew `sdl3 sdl3_ttf sdl3_image` | `libsdl3-dev libsdl3-ttf-dev libsdl3-image-dev` | Build from source |
| libgpiod 2 with C++ bindings | Not used | `libgpiod-dev` | Build from source. Bookworm packages libgpiod 1, which is not compatible. |
| IXWebSocket, spdlog, nlohmann/json, doctest (unit tests only) | Included in `device/third_party/` | Included | Included |

### macOS

Install the Xcode Command Line Tools with `xcode-select --install` if they are not already installed, then:

```bash
brew install sdl3 sdl3_ttf sdl3_image pkg-config
cd ~/bbox_controller/device
make mac
./dist/mac/behavior_box_device
```

The macOS build always runs in simulation mode. See [device/README.md](../device/README.md#simulation-mode).

### Raspberry Pi OS Trixie

These steps apply to Raspberry Pi OS Trixie and later only. Build on the Pi itself:

```bash
sudo apt update
sudo apt install build-essential pkg-config libsdl3-dev libsdl3-ttf-dev libsdl3-image-dev libgpiod-dev
cd ~/bbox_controller/device
make pi
./dist/pi/behavior_box_device --name <name>
```

The Pi must be prepared as in [Setup and Operation](setup-and-operation.md#1-prepare-the-pi) before the device runs.

### Raspberry Pi OS Bookworm

These steps apply to Raspberry Pi OS Bookworm only. Bookworm does not package SDL3 or libgpiod 2. These steps build SDL3, SDL3_ttf, SDL3_image, and libgpiod from source and install them to `/usr/local`. Steps 2 to 5 download and build in `~/build-deps`, which can be deleted afterwards. Release builds do not run on Bookworm.

1. Install the build tools and display libraries:

   ```bash
   sudo apt update
   sudo apt install build-essential cmake git pkg-config curl \
     libdrm-dev libgbm-dev libegl-dev libgles-dev \
     libwayland-dev libxkbcommon-dev wayland-protocols libx11-dev libxext-dev
   ```

2. Build and install SDL3. SDL_ttf and SDL_image require SDL 3.2.6 or later.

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

4. Build and install SDL3_image:

   ```bash
   cd ~/build-deps
   git clone --depth 1 --branch release-3.2.6 https://github.com/libsdl-org/SDL_image.git
   cmake -S SDL_image -B SDL_image/build -DCMAKE_BUILD_TYPE=Release
   cmake --build SDL_image/build -j4
   sudo cmake --install SDL_image/build
   ```

5. Build and install libgpiod 2 with its C++ bindings:

   ```bash
   cd ~/build-deps
   curl -LO https://mirrors.edge.kernel.org/pub/software/libs/libgpiod/libgpiod-2.2.1.tar.xz
   tar -xf libgpiod-2.2.1.tar.xz
   cd libgpiod-2.2.1
   ./configure --enable-bindings-cxx
   make -j4
   sudo make install
   ```

6. Refresh the library cache and check the versions:

   ```bash
   sudo ldconfig
   pkg-config --modversion sdl3 sdl3-ttf sdl3-image libgpiodcxx
   ```

   This prints four versions, the last starting with `2.`.

7. Build the device:

   ```bash
   cd ~/bbox_controller/device
   make pi
   ```

Newer `release-3.x` tags of SDL, SDL_ttf, and SDL_image, and newer 2.x releases of libgpiod, can be used in place of the versions above. Each SDL_ttf and SDL_image release sets a minimum SDL version (`SDL_REQUIRED_VERSION` in its `CMakeLists.txt`), and the SDL tag must meet it.

### Building for the Pi in Docker

Builds the Pi version on another computer with Docker. Run from `device/` with Docker running.

| Command | Image | Output | Requirements on the Pi |
| --- | --- | --- | --- |
| `make pi-trixie` | `docker/trixie.dockerfile`: Debian Trixie packages | `dist/pi-trixie/` | Runtime packages from [Setup and Operation](setup-and-operation.md#1-prepare-the-pi) |
| `make pi-bookworm` | `docker/bookworm.dockerfile`: SDL3, SDL3_ttf, SDL3_image, and libgpiod built from source | `dist/pi-bookworm/`, with those libraries in `lib/` | None. The executable loads the libraries from `lib/` next to it. |

* Each target builds the image, then runs `make pi` in it on the mounted `device/` folder. Output files are owned by the current user.
* The first run builds the image, which takes about a minute for Trixie and several minutes for Bookworm. Later runs reuse the image and compile only changed files.
* A Mac with Apple silicon builds natively. Other computers emulate 64-bit ARM, which is slower.
* Library versions in `bookworm.dockerfile` are set by the `ARG` lines at its top.

Copy the executable, `assets/`, and for Bookworm `lib/`, to one folder on the Pi. `obj/` is not needed. For example, over the box's Wi-Fi with SSH enabled on the Pi:

```bash
scp -r dist/pi-trixie/behavior_box_device dist/pi-trixie/assets <user>@10.42.0.1:~/bbox-device/
scp -r dist/pi-bookworm/behavior_box_device dist/pi-bookworm/assets dist/pi-bookworm/lib <user>@10.42.0.1:~/bbox-device/
```

### Make Targets

Run from `device/`.

| Command | Result |
| --- | --- |
| `make mac` | Builds `dist/mac/behavior_box_device`, simulation mode |
| `make pi` | Builds `dist/pi/behavior_box_device`, for the Raspberry Pi 5. Run on the Pi. |
| `make pi-trixie` | Builds `dist/pi-trixie/behavior_box_device` in Docker, for Raspberry Pi OS Trixie |
| `make pi-bookworm` | Builds `dist/pi-bookworm/behavior_box_device` in Docker, for Raspberry Pi OS Bookworm, with its libraries in `dist/pi-bookworm/lib/` |
| `make test` | Builds `dist/test/run_tests` and runs it. Needs only a C++17 compiler. |
| `make clean` | Deletes `dist/` |

* Every `.cpp` file under `src/` and IXWebSocket's sources are compiled with `g++ -std=c++17 -O2 -pthread`. First-party sources also get `-Wall -Wextra`, vendored sources and headers do not. New source files do not need adding to the makefile.
* Object files are kept per target. A rebuild compiles only changed files. Every object depends on the makefile, so changing it rebuilds everything.
* Add `-j<N>` to build `N` files at once, for example `make -j8 mac`. A first build compiles all of IXWebSocket and takes several minutes without it. For the Docker targets, set `JOBS` instead, for example `make pi-trixie JOBS=8`.
* `make test` compiles every `.cpp` file in `tests/` with the `src/` files it tests, which are listed in `TEST_SRCS`. Only sources that need neither SDL nor libgpiod can be tested, `Gpio` is tested through a fake backend in `tests/test_gpio.h`. Arguments after the executable select tests, for example `dist/test/run_tests --test-case="Gpio*"`.
* `assets/` is copied next to the executable. The device must be run from a folder containing `assets/`.
* `BUNDLE_LOCAL_LIBS=1`, set by `make pi-bookworm`, copies the executable's libraries from `/usr/local/lib` into `lib/` next to it, and sets its rpath to `$ORIGIN/lib`.
* `make pi` defines `TARGET_PI`, which selects `PiGpioBackend`, fullscreen displays, and the Wi-Fi access point, and links libgpiod's C++ bindings (`pkg-config libgpiodcxx`). `src/hardware/gpio_backend_pi.cpp` is listed in `PI_ONLY_SRCS` and left out of the macOS build.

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
| `yarn electron:build` | Builds the interface and packages the application with electron-builder into `release/` |

During development, run `yarn vite:dev` and `yarn electron:dev` in separate terminals. The interface reloads when files in `src/` change. Changes to `main.js` or `preload.js` require restarting `yarn electron:dev`.

Runtime dependencies: Electron, React 19, Blueprint 6 (`core`, `select`, `table`), Zod 4, `ws`, lodash, consola.

## Running Both Locally

The device and dashboard can run on one Mac, with the device in simulation mode.

1. Build and start the device: `cd ~/bbox_controller/device && make mac && ./dist/mac/behavior_box_device`.
2. In a second terminal: `cd ~/bbox_controller/dashboard && yarn install && yarn vite:dev`.
3. In a third terminal: `cd ~/bbox_controller/dashboard && yarn electron:dev`.
4. In the dashboard, click *Add Device*, keep the address `localhost` and port `8765`, and click *Add*, then *Connect*.

## Versions

| Application | Set in | Used |
| --- | --- | --- |
| Device | `kDeviceVersion` in `device/src/version.h` | Logged at startup, sent in `device_info` |
| Dashboard | `version` in `dashboard/package.json` | Window title, saved as `dashboard_version` in protocol files |

Both versions must match the release tag, for example `v1.4.0`.

## Publishing a Release

1. Set the same version in `device/src/version.h` and `dashboard/package.json`, and merge to `main`.
2. Publish a GitHub release with the tag `v<version>`.

Publishing runs `.github/workflows/release.yml`:

1. Fails unless the release tag (without the leading `v`) equals both the dashboard and device versions.
2. Builds the dashboard on `macos-latest` (DMG, arm64 and x64) and `windows-latest` (NSIS installer, x64), with Node 22 and without code signing.
3. Runs the device unit tests (`make test`), then builds the device, on `macos-latest` (`make mac`) and in a `debian:trixie` container on `ubuntu-24.04-arm` (`make pi`, with `libgpiod-dev` installed). A failing test stops that platform's build. Each is packaged as a `.tar.gz` containing the executable, `assets/`, the device README, and the licenses of the third-party code in the executable (doctest is excluded). SDL and libgpiod are not included.
4. Generates `SHA256SUMS.txt` and attaches all files to the release.

| Artifact | Platform |
| --- | --- |
| `bbox-dashboard-<version>-mac-arm64.dmg` | Dashboard, macOS Apple silicon |
| `bbox-dashboard-<version>-mac-x64.dmg` | Dashboard, macOS Intel |
| `bbox-dashboard-<version>-win-x64.exe` | Dashboard, Windows |
| `bbox-device-<version>-pi-arm64.tar.gz` | Device, Raspberry Pi 5 with Raspberry Pi OS Trixie or later |
| `bbox-device-<version>-mac-arm64.tar.gz` | Device, macOS simulation |
