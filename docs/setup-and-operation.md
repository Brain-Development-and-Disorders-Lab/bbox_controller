# Setup and Operation

Setting up a behavior box and a dashboard computer, checking the hardware, and running sessions. These steps use release builds on Raspberry Pi OS Trixie or Bookworm. `<os>` below is `trixie` or `bookworm`, matching the Pi. Building from source is covered in [Building and Releasing](building-and-releasing.md).

The device is started by hand from a terminal on the Pi. It does not start on boot.

## What You Need

| Item | Notes |
| --- | --- |
| Raspberry Pi 5 | Other Pi models are not supported |
| microSD card | Holds the OS and all session data. Data stays on the Pi until it is synced, and is never deleted by the software. |
| One or two displays | HDMI or DSI. Connected before the device starts. |
| Keyboard and mouse for the Pi | `Esc` on the Pi's keyboard quits the device while its fullscreen windows are open. See [Shut Down](#10-shut-down). |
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
6. Check the date, time, and time zone with `date`. Session folders are named by the Pi's local date. Set the time zone with `sudo raspi-config`, under *Localisation Options*. The Pi sets its clock over the internet, so if the lab router has no internet access, check `date` before running sessions.

## 2. Install the Device

1. Download `bbox-device-<version>-pi-<os>-arm64.tar.gz` and `SHA256SUMS.txt` from the [releases page](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/releases) to the Pi's home folder.
2. Check the download and extract it:

   ```bash
   cd ~
   sha256sum -c --ignore-missing SHA256SUMS.txt
   tar -xzf bbox-device-<version>-pi-<os>-arm64.tar.gz
   ```

   `sha256sum` prints `OK` for the file. The device is in `~/bbox-device-<version>-pi-<os>-arm64/`.

## 3. Connect the Pi to the Lab Router

Connect the Pi's Ethernet port to the lab router. The Pi is reachable on the router's network as `<hostname>.local`. `hostname` prints the hostname, and `hostname -I` the Pi's IP addresses. See [Network](#network).

## 4. Install the Dashboard

Download the installer for the dashboard computer from the [releases page](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/releases): `bbox-dashboard-<version>-mac-arm64.dmg` for Macs with Apple silicon, `-mac-x64.dmg` for Intel Macs, or `-win-x64.exe` for Windows. The builds are not signed.

* **macOS:** open the `.dmg` and drag *Behavior Box Dashboard* into *Applications*. macOS blocks the app the first time it is opened. Open *System Settings*, go to *Privacy & Security*, and click *Open Anyway*. If macOS instead says the app is damaged, run `xattr -cr "/Applications/Behavior Box Dashboard.app"` in Terminal, then open it again.
* **Windows:** run the `.exe` installer. If Windows shows *Windows protected your PC*, click *More info*, then *Run anyway*.

## 5. Start the Device

On the Pi, with the displays connected, open a terminal and run:

```bash
cd ~/bbox-device-<version>-pi-<os>-arm64
./behavior_box_device
```

On startup the device:

1. Takes control of the GPIO pins. If this fails, the device exits. See [Problems](#problems).
2. Opens a fullscreen window on each display, showing *Waiting for connection...*, `<hostname>.local:8765`, and the Pi's IP address and port.

The terminal is hidden behind the fullscreen windows. Log messages are also shown in the dashboard's *Console* once connected. Closing the terminal stops the device.

## 6. Connect the Dashboard

1. Connect the dashboard computer to the lab router's network.
2. Open the dashboard and click *Add Device*. Enter a name, the address shown on the displays (`<hostname>.local`), and port `8765`, then click *Add* (see [Adding a Device](dashboard-workflows.md#adding-a-device)). The device is saved and only needs adding once.
3. Click *Select* on the device, then *Connect* under *Device Information*. The device's tab icon turns green and the displays show *Connected to Dashboard*.

One dashboard computer can connect to every box on the lab router's network at the same time, each in its own tab.

## 7. Check the Hardware

Do this after installing a box, after any wiring change, and after updating the device. All checks are on the device's tab in the dashboard.

1. **Idle state.** With nothing touching the box, every row of *Input Status* is inactive. A row that is active while idle has the wrong polarity. See [Wiring](#wiring).
2. **Water valve.** Set the duration next to *Test Water Delivery* to `100` ms and run it. Check the valve opens briefly, then increase the duration to measure flow. The valve stays open for the full duration, up to 10,000 ms.
3. **Outputs.** Run *Test Lever Lights*, *Test Nose Light*, and *Test Displays*. Each switches on for the duration entered (default 1000 ms), and its indicator turns green when the duration ends. The indicator turns green whether or not the hardware responded. Watch the box to confirm each output. *Test Displays* shows a [test grating](stimuli.md#display-test) on each display, using the values in *Display Settings* (see [Configuring the Displays](dashboard-workflows.md#configuring-the-displays)).
4. **Inputs.** Run *Test Levers* and press each lever within 10 seconds. Run *Test IR* and break the nose poke beam within 10 seconds. Each indicator turns green when the inputs are seen, or red after 10 seconds without them. *Input Status* also shows each press as it happens.

## 8. Run a Session

1. Enter the subject. It names the session's folder, so enter each subject the same way every time (see [Storage Location](data.md#storage-location)).
2. Click *Choose a protocol file...*, select a protocol, check it, and click *Confirm*. Protocols are created with *New Protocol* (see [Creating a Stage](dashboard-workflows.md#creating-a-stage)).
3. Click *Start Session*. The tab icon pulses green, and *Session Statistics* updates as trials run.
4. Click *Statistics* to view the session's plots (see [Statistics Plots](statistics-plots.md)).
5. The session ends when the session duration passes or *Stop Session* is clicked.

The session is saved on the Pi one trial at a time, and continues if the dashboard disconnects. See [How a Session Ends](../dashboard/README.md#how-a-session-ends).

## 9. Copy the Data

While connected, click *Sync Data*. Files the dashboard computer does not already have are copied into its data directory (`Documents/Behavior Box/Data` by default), under `Subjects/<subject>/<date>/<number>/`. See [Data Sync](data.md#data-sync). The files and their contents are described in [Data](data.md).

## 10. Shut Down

1. Stop any running session, or let it finish, and sync the data.
2. Press `Esc` on the Pi's keyboard. The device stops any running session, saves it, switches every output off, and quits.
3. Shut the Pi down from the desktop menu, or with `sudo poweroff`, before removing power. Removing power while a session is running loses the trial in progress, and can corrupt the microSD card.

If the device is stopped by `kill -9`, by a crash, or by removing power, the outputs can stay on, including the water valve. Start the device again, or power off the Pi, to switch them off.

## Network

The boxes and the dashboard computer share one dedicated lab router. Each Pi is connected by Ethernet.

* Dashboards reach each box at `<hostname>.local`. This uses multicast DNS, which the router must not block.
* Each box's hostname must be unique on the network.
* The device accepts commands from any computer that can reach its port, without authentication. Only lab computers are connected to the router.

## Updating the Device

1. Quit the device with `Esc`, and connect the Pi to the internet (see [Network](#network)).
2. Download and extract the new release as in [Install the Device](#2-install-the-device). Each version extracts to its own folder, and session data in `~/bbox_data` is not affected.
3. Start the device from the new folder, then check the hardware again (step 7).

The dashboard and device versions must match: update both to the same release. The dashboard shows the device's version under *Device Information*, and does not start sessions while the versions differ.

## Wiring

Pins use BCM numbering. Every input has the Pi's internal pull-up resistor enabled and is [debounced](device-architecture.md#input-debounce).

| BCM pin | Channel | Active when |
| --- | --- | --- |
| 24 | Left lever (input) | High |
| 23 | Right lever (input) | High |
| 17 | Nose poke IR beam (input) | High: the IR receiver pulls the pin low while the beam is unbroken |
| 22 | Left lever light (output) | High |
| 26 | Right lever light (output) | High |
| 27 | Nose light (output) | High |
| 25 | Water valve (output) | High |

The pins and polarity are set in [device/src/hardware/pins.h](../device/src/hardware/pins.h). Release builds use the values above. To change a polarity, flip that channel's `activeLow` and rebuild the device ([Building and Releasing](building-and-releasing.md#device)).

## Problems

| Symptom | Cause and fix |
| --- | --- |
| `[GPIO] Unable to claim the GPIO pins`, and the device exits | The user is not in the `gpio` group, or another process holds a pin. `gpioinfo` lists each pin's consumer. |
| `[GPIO] /dev/gpiochip0 is "...", not "pinctrl-rp1"` | The Pi is not a Raspberry Pi 5, or its kernel numbers the header chip differently. `gpiodetect` lists the chips. Update the OS. |
| `error while loading shared libraries` | On Trixie, a library from step 1.3 is not installed. On Bookworm, `lib/` is missing from the device folder. |
| The dashboard shows *Connection Error* | The dashboard computer is not on the lab router's network, the device is not running, or the address is wrong. If `<hostname>.local` does not connect, try the IP address shown on the displays. |

Other device messages are listed in [device/README.md](../device/README.md#troubleshooting) and dashboard problems in [dashboard/README.md](../dashboard/README.md#troubleshooting).
