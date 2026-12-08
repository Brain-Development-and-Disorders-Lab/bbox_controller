# Setup and Operation

Setting up a behavior box and a dashboard computer, checking the hardware, and running sessions. These steps use release builds on Raspberry Pi OS Trixie. Building from source is covered in [Building and Releasing](building-and-releasing.md). Release builds do not run on Raspberry Pi OS Bookworm. On Bookworm, the device is built as in [Raspberry Pi OS Bookworm](building-and-releasing.md#raspberry-pi-os-bookworm) or [in Docker](building-and-releasing.md#building-for-the-pi-in-docker), in place of step 3 of [Prepare the Pi](#1-prepare-the-pi) and [Install the Device](#2-install-the-device). The device is started by hand from a terminal on the Pi. It does not start on boot.

## What You Need

| Item | Notes |
| --- | --- |
| Raspberry Pi 5 | Other Pi models are not supported |
| microSD card | Holds the OS and all session data. Data stays on the Pi until it is synced, and is never deleted by the software. |
| One or two displays | HDMI or DSI. Connected before the device starts. |
| Keyboard and mouse for the Pi | `Esc` on the Pi's keyboard quits the device while its fullscreen windows are open. See [Shut Down](#10-shut-down). |
| Behavior box wiring | Levers, nose poke, lights, and water valve connected to the GPIO pins in [Wiring](#wiring) |
| Dashboard computer | macOS or Windows, with Wi-Fi |
| Internet access for the Pi during installation | Ethernet, or Wi-Fi before the device first runs. See [Network](#network). |

## 1. Prepare the Pi

1. Flash **Raspberry Pi OS (64-bit), Trixie, with desktop** to the microSD card with Raspberry Pi Imager. The access point needs NetworkManager and permission to manage network connections, which the desktop image's default user has.
2. Boot the Pi, complete the first-boot setup, and connect it to the internet.
3. Update the system and install the libraries the device needs:

   ```bash
   sudo apt update && sudo apt full-upgrade
   sudo apt install libsdl3-0 libsdl3-ttf0 libgpiod3
   ```

4. Confirm the user can access the GPIO pins. `groups` must list `gpio`. The user created during setup is in this group. For any other user, run `sudo usermod -aG gpio <user>` and log in again.
5. Confirm the GPIO chip. `gpiodetect` (from `sudo apt install gpiod`) must list `gpiochip0 [pinctrl-rp1]`.

## 2. Install the Device

1. Download `bbox-device-<version>-pi-arm64.tar.gz` and `SHA256SUMS.txt` from the [releases page](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/releases) to the Pi's home folder.
2. Check the download and extract it:

   ```bash
   cd ~
   sha256sum -c --ignore-missing SHA256SUMS.txt
   tar -xzf bbox-device-<version>-pi-arm64.tar.gz
   ```

   `sha256sum` prints `OK` for the file. The device is in `~/bbox-device-<version>-pi-arm64/`.

## 3. Choose a Device Name

The name identifies the box in the dashboard and is the Wi-Fi network name **and** password. It must be 8 to 32 characters of letters, digits, `_`, or `-`, for example `bbox_room2_box1`.

Always pass the same name with `--name`. Without it the device picks a random name on each start, and the Wi-Fi network name and password change with it.

## 4. Install the Dashboard

Download the installer for the dashboard computer from the [releases page](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/releases): `bbox-dashboard-<version>-mac-arm64.dmg` for Macs with Apple silicon, `-mac-x64.dmg` for Intel Macs, or `-win-x64.exe` for Windows. The builds are not signed.

* **macOS:** open the `.dmg` and drag *Behavior Box Dashboard* into *Applications*. macOS blocks the app the first time it is opened. Open *System Settings*, go to *Privacy & Security*, and click *Open Anyway*. If macOS instead says the app is damaged, run `xattr -cr "/Applications/Behavior Box Dashboard.app"` in Terminal, then open it again.
* **Windows:** run the `.exe` installer. If Windows shows *Windows protected your PC*, click *More info*, then *Run anyway*.

## 5. Start the Device

On the Pi, with the displays connected, open a terminal and run:

```bash
cd ~/bbox-device-<version>-pi-arm64
./behavior_box_device --name <name>
```

On startup the device:

1. Switches the Pi's Wi-Fi to an access point named `<name>`, with `<name>` as the password. See [Network](#network).
2. Claims the GPIO pins. If this fails, the device exits. See [Problems](#problems).
3. Opens a fullscreen window on each display, showing *Waiting for connection...*, the device name, and its address. With NetworkManager's default hotspot settings, the address is `10.42.0.1:8765`.

The terminal is hidden behind the fullscreen windows. Log messages are also shown in the dashboard's *Console* once connected. Closing the terminal stops the device.

Run the device from a terminal on the Pi itself. An SSH session over Wi-Fi disconnects when the access point starts, which stops the device.

## 6. Connect the Dashboard

1. On the dashboard computer, join the Wi-Fi network named after the device, using the device name as the password. The computer has no internet access while on this network.
2. Open the dashboard and click *Add Device*. Enter a name, the IP address shown on the displays (`10.42.0.1`), and port `8765`, then click *Add*. The device is saved and only needs adding once.
3. Click *Select* on the device, then *Connect* under *Device Information*. The device's tab icon turns green and the displays show *Connected to Dashboard*.

Every box uses the same address, `10.42.0.1`, on its own Wi-Fi network. A dashboard computer joins one Wi-Fi network at a time, and connects to one box at a time. Running several boxes at once requires one dashboard computer per box.

## 7. Check the Hardware

Do this after installing a box, after any wiring change, and after updating the device. All checks are on the device's tab in the dashboard.

1. **Idle state.** With nothing touching the box, every row of *Input Status* is inactive. A row that is active while idle has the wrong polarity. See [Wiring](#wiring).
2. **Water valve.** Set the duration next to *Test Water Delivery* to `100` ms and run it. Check the valve opens briefly, then increase the duration to measure flow. The valve stays open for the full duration.
3. **Outputs.** Run *Test Lever Lights*, *Test Nose Light*, and *Test Displays*. Each switches on for the duration entered (default 1000 ms), and its indicator turns green when the duration ends. The indicator turns green whether or not the hardware responded. Watch the box to confirm each output. *Test Displays* shows a vertical grating drifting toward the nose on the left display and a horizontal grating drifting up on the right display, using the values in *Display Settings* (see [Stimuli](stimuli.md#display-settings)).
4. **Inputs.** Run *Test Levers* and press each lever within 10 seconds. Run *Test IR* and break the nose poke beam within 10 seconds. Each indicator turns green when the inputs are seen, or red after 10 seconds without them. *Input Status* also shows each press as it happens.

## 8. Run a Session

1. Enter the subject.
2. Click *Choose a protocol file...*, select a protocol, check it, and click *Confirm*. Protocols are created with *New Protocol*. See [dashboard/README.md](../dashboard/README.md#protocols).
3. Click *Start Session*. The tab icon pulses green, and *Session Statistics* updates as trials run.
4. The session ends when the protocol's timeline finishes, or when *Stop Session* is clicked.

The session is saved on the Pi as it runs, one trial at a time. If the dashboard disconnects, the session continues. Reconnect to see its progress.

## 9. Copy the Data

While connected, click *Sync Data*. Files the dashboard computer does not already have are copied into its data directory (`Documents/Behavior Box/Data` by default), under `Subjects/<subject>/<date>/<NNN>/`. A session still running is skipped until it ends. Existing files are never overwritten, and the Pi keeps its copies.

The file contents are described in [Data](data.md).

## 10. Shut Down

1. Stop any running session, or let it finish, and sync the data.
2. Press `Esc` on the Pi's keyboard. The device stops any running session, saves it, switches every output off, and quits.
3. Shut the Pi down from the desktop menu, or with `sudo poweroff`, before removing power. Removing power while a session is running loses the trial in progress, and can corrupt the microSD card.

If the device is stopped by `kill -9`, by a crash, or by removing power, the outputs can stay on, including the water valve. Start the device again, or power off the Pi, to switch them off.

## Network

Starting the access point replaces the Pi's existing Wi-Fi connection. The access point stays up after the device quits. While it is up, the Pi has no internet access over Wi-Fi. To reach the internet, for example to install an update:

* Connect an Ethernet cable, or
* Stop the access point with `nmcli connection down bbox-hotspot`, then join a Wi-Fi network from the desktop's network menu.

The device starts the access point again the next time it runs.

## Updating the Device

1. Quit the device with `Esc`, and connect the Pi to the internet (see [Network](#network)).
2. Download and extract the new release as in [Install the Device](#2-install-the-device). Each version extracts to its own folder, and session data in `~/bbox_data` is not affected.
3. Start the device from the new folder, then check the hardware again (step 7).

The dashboard and device versions must match. The dashboard shows the device's version under *Device Information*.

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

The pins and polarity are set in [device/src/hardware/pins.h](../device/src/hardware/pins.h). Release builds use the values above. To change a polarity, flip that channel's `activeLow`, then rebuild the device as described in [Building and Releasing](building-and-releasing.md#device).

## Problems

| Symptom | Cause and fix |
| --- | --- |
| `[GPIO] Unable to claim the GPIO pins`, and the device exits | The user is not in the `gpio` group, or another process holds a pin. `gpioinfo` lists each pin's consumer. |
| `[GPIO] /dev/gpiochip0 is "...", not "pinctrl-rp1"` | The Pi is not a Raspberry Pi 5, or its kernel numbers the header chip differently. `gpiodetect` lists the chips. Update the OS. |
| `error while loading shared libraries` | A library from step 1.3 is not installed. |
| `[Networking] nmcli failed to start the access point` | The device keeps running on the Pi's current network, at the address shown on the displays. Check `nmcli` works for the current user. |
| The dashboard shows *Connection Failed* | The dashboard computer is not on the box's Wi-Fi network, or the device is not running. |

Other device messages are listed in [device/README.md](../device/README.md#troubleshooting) and dashboard problems in [dashboard/README.md](../dashboard/README.md#troubleshooting).
