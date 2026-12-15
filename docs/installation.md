# Installation

Setting up a behavior box's Raspberry Pi, the lab network, and the dashboard computer. This is done once for each box and each dashboard computer. Running sessions is covered in [Running a Session](dashboard.md#running-a-session).

These steps install release builds. `<os>` below is `trixie` or `bookworm`, matching the Pi's operating system. Building from source is covered in [Building and Releasing](building-and-releasing.md).

## What You Need

| Item | Notes |
| --- | --- |
| Raspberry Pi 5 | Other Pi models are not supported |
| microSD card | Holds the operating system and all session data. Data stays on the Pi until it is copied, and is never deleted by the software. |
| One or two displays | HDMI or DSI. Connected before the device starts. |
| Keyboard and mouse for the Pi | Used to start and quit the device |
| Behavior box wiring | Levers, nose poke, lights, and water valve connected to the GPIO pins in [Wiring](#wiring) |
| Dashboard computer | macOS or Windows |
| Lab router | Every Pi is connected to it by Ethernet, and the dashboard computer joins its network. See [Network](#network). |
| Internet access for the Pi during installation | Through the lab router, or another network |

## 1. Prepare the Pi

1. Flash **Raspberry Pi OS (64-bit), Trixie, with desktop** (or Bookworm) to the microSD card with Raspberry Pi Imager. Set a hostname that identifies the box, for example `bbox-room2-box1`. It must be letters, digits, and `-`, and is how the dashboard finds the box. It can be changed later with `sudo raspi-config`.
2. Boot the Pi, complete the first-boot setup, and connect it to the internet.
3. Update the system:

   ```bash
   sudo apt update && sudo apt full-upgrade
   ```

   On Trixie, also install the libraries the device needs. The Bookworm release build includes them.

   ```bash
   sudo apt install libsdl3-0 libsdl3-ttf0 libgpiod3
   ```

4. Confirm the user can access the GPIO pins. `groups` must list `gpio`. The user created during setup is in this group. For any other user, run `sudo usermod -aG gpio <user>` and log in again.
5. Confirm the GPIO chip. `gpiodetect` (from `sudo apt install gpiod`) must list `gpiochip0 [pinctrl-rp1]`.
6. Check the date, time, and time zone with `date`. Session folders are named by the Pi's local date. Set the time zone with `sudo raspi-config`, under *Localisation Options*. The Pi sets its clock over the internet. If the lab router has no internet access, check `date` before running sessions.

## 2. Install the Device

1. Download `bbox-device-<version>-pi-<os>-arm64.tar.gz` and `SHA256SUMS.txt` from the [releases page](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/releases) to the Pi's home folder.
2. Check the download and extract it:

   ```bash
   cd ~
   sha256sum -c --ignore-missing SHA256SUMS.txt
   tar -xzf bbox-device-<version>-pi-<os>-arm64.tar.gz
   ```

   `sha256sum` prints `OK` for the file. The device is in `~/bbox-device-<version>-pi-<os>-arm64/`.

## 3. Wire the Box

Connect the box to the GPIO pins listed in [Wiring](#wiring).

## 4. Connect the Pi to the Lab Router

Connect the Pi's Ethernet port to the lab router. The Pi is reachable on the router's network as `<hostname>.local`. `hostname` prints the hostname, and `hostname -I` the Pi's IP addresses.

## 5. Install the Dashboard

Download the installer for the dashboard computer from the [releases page](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/releases). The builds are not signed.

| Computer | Download |
| --- | --- |
| Mac with Apple silicon | `bbox-dashboard-<version>-mac-arm64.dmg` |
| Mac with an Intel processor | `bbox-dashboard-<version>-mac-x64.dmg` |
| Windows | `bbox-dashboard-<version>-win-x64.exe` |

### macOS

1. Open the `.dmg` and drag *Behavior Box Dashboard* into *Applications*.
2. Open the app. macOS blocks it the first time. If macOS instead says the app is damaged, run `xattr -cr "/Applications/Behavior Box Dashboard.app"` in Terminal, then open it again. Otherwise, open *System Settings*, go to *Privacy & Security*, and click *Open Anyway*.
3. Click "Allow" when prompted to give permission to the application to view devices on the local network.

> [!IMPORTANT]
> Due to an issue with Electron in v1.4.0, the application cannot be launched directly from Launchpad or Spotlight after installation. It must be launched via Terminal by running: `/Applications/Behavior\ Box\ Dashboard.app/Contents/MacOS/Behavior\ Box\ Dashboard`. This will be fixed in a future release. Otherwise, the dashboard will fail to connect to devices on the same network.

### Windows

1. Run the `.exe` installer.
2. If Windows shows *Windows protected your PC*, click *More info*, then *Run anyway*.

## 6. Add the Box to the Dashboard

1. Start the device on the Pi (see [Start the Device](device.md#starting-the-device)).
2. Add the box to the dashboard and connect to it (see [Adding a Device](dashboard.md#adding-a-device)).
3. Set the display geometry (see [Display Settings](dashboard.md#display-settings)).
4. Run every hardware test (see [Hardware Tests](dashboard.md#hardware-tests)).

## Wiring

Pins use BCM numbering. Every input has the Pi's internal pull-up resistor enabled. An input must hold a new state for 10 ms to count as a change.

| BCM pin | Channel | Active when |
| --- | --- | --- |
| 24 | Left lever (input) | High |
| 23 | Right lever (input) | High |
| 17 | Nose poke IR beam (input) | High: the IR receiver pulls the pin low while the beam is unbroken |
| 22 | Left lever light (output) | High |
| 26 | Right lever light (output) | High |
| 27 | Nose light (output) | High |
| 25 | Water valve (output) | High |

Release builds use these pins and polarities. Changing them requires building the device from source: they are set in [device/src/hardware/pins.h](../device/src/hardware/pins.h).

## Network

The boxes and the dashboard computer share one dedicated lab router. Each Pi is connected by Ethernet.

* The dashboard reaches each box at `<hostname>.local`. This uses multicast DNS, which the router must not block.
* Each box's hostname must be unique on the network.
* The device accepts commands from any computer that can reach it, without a password. Only lab computers are connected to the router.

## Updating

The dashboard and every device must run the same version. The dashboard does not start sessions on a device with a different version (see [Versions](dashboard.md#versions)). Update all of them to the same release.

### Device

1. Quit the device with `Esc`, and connect the Pi to the internet.
2. Download and extract the new release as in [Install the Device](#2-install-the-device). Each version extracts to its own folder. Session data in `~/bbox_data` is not affected.
3. Start the device from the new folder, then run every [hardware test](dashboard.md#hardware-tests).

### Dashboard

Install the new release as in [Install the Dashboard](#5-install-the-dashboard).
