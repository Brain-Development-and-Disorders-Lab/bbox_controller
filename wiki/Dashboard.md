Using the dashboard to add and connect devices, set up the displays, test a box, create protocols, run sessions, view session statistics, and copy session data. The dashboard's internals are described in [Architecture](#architecture), at the end of this page.

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/main.png" width="800" alt="The dashboard connected to a device after an example session. The left panel lists devices and shows the selected device's information. The right panel shows session controls, input status, hardware tests, session statistics, and the device's console log.">

The left side of the window lists devices and shows information about the selected device. The right side has a tab for each device. One dashboard can connect to every box on the lab network at the same time, each in its own tab.

## Adding a Device

Click *Add Device* at the top of the device list.

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/device-add-window.png" width="800" alt="The dashboard with no devices added and the Add Device dialog open over it.">

| Field | Description | Default |
| --- | --- | --- |
| Device Name | The name shown in the device list and on the device's tab. Any text except blank. | Empty |
| Device Address | The device's hostname, such as `bbox-1.local`, or its IP address. Use the address shown on the device's displays. A device running on the same computer uses `localhost`. | `localhost` |
| Device Port | The port the device listens on, from 1 to 65535. | `8765` |

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/device-add-filled.png" width="340" alt="The Add Device dialog with the name Box 1, the address bbox-1.local, and the port 8765.">

A field with an invalid value shows a message under it, and *Add* stays disabled until every field is valid. A hostname is made of letters, digits, and `-`, in parts separated by `.`, such as `bbox-1.local`. Each part is 1 to 63 characters and cannot start or end with `-`.

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/device-add-invalid.png" width="340" alt="The Add Device dialog with the address bbox 1 and an empty port. Messages under both fields describe the valid values, and Add is disabled.">

Two devices cannot share an address and port. Addresses are compared ignoring case, and `localhost` and `127.0.0.1` count as the same address.

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/device-add-duplicate.png" width="340" alt="The Add Device dialog for Box 2 with the address and port of Box 1. A message says they are already used by Box 1, and Add is disabled.">

Click *Add* to save the device. Devices are saved in the [devices directory](#settings) and loaded when the dashboard starts. A device only needs adding once.

### Editing or Removing a Device

Click *Edit* in the device list. The dialog has the same fields, and *Remove* deletes the device after a confirmation. *Edit* is enabled only while the device is disconnected.

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/device-edit.png" width="340" alt="The Edit Device dialog for Box 1, with Remove at the bottom left and Cancel and Save at the bottom right.">

## Connecting

Click *Select* in the device list to show the device's information and its tab, then click *Connect* under *Device Information*.

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/device-selected.png" width="800" alt="The dashboard with Box 1 selected. The left panel shows its name, address, and Disconnected status with the Connect button. The right panel shows the device tab.">

The icon on the device's tab shows its state:

| Icon | State |
| --- | --- |
| Red | Disconnected |
| Pulsing orange | Connecting |
| Green | Connected |
| Pulsing green | Running a session |

When the connection opens, the device's displays show *Connected to Dashboard*. The device sends its recent log lines and the progress and trials of its current or last session. A dashboard that connects or reconnects during a session shows its progress, console, and plots.

A connection that does not open within 5 seconds fails. A connected device that stops responding for 5 to 10 seconds is disconnected with the error *Device stopped responding*. Click *Disconnect* to close the connection. A running session continues on the device after the dashboard disconnects.

### Device Information

While connected, *Device Information* shows the device's software version, platform (*Simulated* or *Raspberry Pi*), hostname, operating system, the time the device started, and its free storage when the connection opened. These are cleared on disconnect.

## Versions

The dashboard's version is shown at the bottom of the device list.

* When the device's version differs from the dashboard's, *Device Information* shows *Version Mismatch*, and *Start Session* is disabled. Its tooltip shows both versions.
* When a newer release is published on GitHub, *Update Available* is shown beside the dashboard's version, and under *Device Information* for a connected device with the dashboard's version. Clicking the tag beside the dashboard's version opens the release page. The dashboard checks for a new release at startup and every 6 hours, and works without internet access.

Updating is described in [Updating](Installation#updating).

## Device Tab

| Section | Contents | Described in |
| --- | --- | --- |
| Session controls | Subject, protocol, *Display Settings*, *Start Session*, and *Stop Session* | [Running a Session](#running-a-session), [Protocols](#protocols), [Display Settings](#display-settings) |
| Input Status | Live state of each lever, light, the nose poke, and the water valve | [Input Status](#input-status) |
| Test Status | The hardware tests | [Hardware Tests](#hardware-tests) |
| Session Statistics | Trial count, active trial, timers, the session's folder, and *Statistics* | [Monitoring a Session](#monitoring-a-session), [Statistics Plots](#statistics-plots) |
| Console | The device's log | [Console](#console) |

The subject and loaded protocol are not saved when the dashboard closes. Display settings are saved with the device.

### Console

The *Console* shows the last 1000 log lines from the device, colored by level: green for success, orange for warnings, and red for errors. The device sends its recent lines when the dashboard connects. The console is cleared when a new connection starts.

The dashboard adds these lines:

| Line | Meaning |
| --- | --- |
| `----- Connected at <time> -----` | The connection opened |
| `----- Disconnected at <time> -----` | The connection closed |
| `----- Connection failed at <time> -----` | The connection did not open |

Device log messages are listed in [Troubleshooting](Device#troubleshooting) on the device page.

## Settings

Click *Settings*, next to *Add Device*, to choose where the dashboard stores files. Click *Choose...* to pick a folder, then *Save*. *Reset to Defaults* restores the default folders.

| Setting | Description | Default |
| --- | --- | --- |
| Data Directory | Where *Sync Data* copies session data (see [Session Data](Session-Data)) | `Documents/Behavior Box/Data` |
| Protocol Directory | Where protocol files are opened from and saved to by default | `Documents/Behavior Box/Protocols` |
| Devices Directory | Where the device list, `devices.json`, is stored, including each device's display settings | The application's user data folder |

* The devices directory can be changed only while every device is disconnected. The device list is copied to the new folder, unless that folder already has one, and the list is then loaded from the new folder.
* The protocol directory is created when a protocol is first opened or saved.

## Display Settings

Click *Display Settings* in the device tab's session controls. The settings belong to the device and are saved with it. They are sent to the device when a session or the display test starts, and are read-only while a session runs.

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/display-window.png" width="800" alt="The device tab with the Display Settings dialog open over it.">

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/display-default.png" width="560" alt="The Display Settings dialog with the default settings.">

### Settings for Both Displays

| Field | Description | Range | Default |
| --- | --- | --- | --- |
| Brightness | The mean gray level of both displays, as a percentage of the full output range. The background is drawn at this level, and the grating varies around it. | 0 to 100 % | 50 % |
| Border Width | The width of a ring drawn around the stimulus circle while a grating is shown, in degrees of visual angle. 0 draws no border. | 0 to 5 ° | 0 ° |
| Border Color | The color of the border. | Black or White | Black |

*Maximum Grating Swing* is calculated, not entered. It is the largest change from the background a grating can make, as a percentage of the output range: the smaller of the brightness and 100 minus the brightness. At 50 % brightness a grating can use the full range. At 80 % it can change by at most 20 % in either direction.

### Settings for Each Display

| Field | Description | Range | Default |
| --- | --- | --- | --- |
| Eye-to-Screen Distance | The distance from the subject's eye to the center of the display, measured perpendicular to the display. Used to convert degrees of visual angle to pixels. | 5 to 60 cm | 25 cm |
| Stimulus Radius | The radius of the stimulus circle, in degrees of visual angle. | 0.5 to 32 ° | 20 ° |

The rows below them are calculated from the settings, at the center of each display:

| Row | Description |
| --- | --- |
| Pixels per Degree | Pixels in one degree of visual angle at the entered distance |
| Circle Diameter | The stimulus circle's diameter on the display, in centimeters and pixels |
| Maximum Radius | The largest radius that fits within the display's height, less the border width |

The pixel values in the dialog are for a display 1920 pixels wide. The device uses each display's actual width. Every display is taken to be 52.7 × 29.6 cm.

### Invalid Settings

Each invalid setting is listed in red at the bottom of the dialog, and *Save* stays disabled until all are corrected. In this example, a 30° radius does not fit on the left display at 25 cm with a 2° border.

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/display-invalid.png" width="560" alt="The Display Settings dialog with a 2 degree white border and a 30 degree left radius. A message says the radius exceeds the maximum of 28.6 degrees at 25 cm, and Save is disabled.">

*Reset to Defaults* restores the defaults in the dialog. They are saved only when *Save* is clicked.

## Hardware Tests

Checking a box's inputs and outputs from the dashboard. Run every test after installing a box, after any wiring change, and after updating the device. The tests are in the device tab's *Test Status* section. Click *Test* on a row to run it while the device is connected.

### Input Status

*Input Status* shows the live state of each lever, the nose poke, each light, and the water valve, during tests and sessions. Green is active and red is inactive.

With nothing touching the box, every input is inactive. An input that is active while idle is miswired (see [Wiring](Installation#wiring)).

### Tests

| Row | Action | Passes |
| --- | --- | --- |
| Test Water Delivery | Opens the water valve for the duration entered | When the duration ends |
| Test Lever Lights | Switches both lever lights on for the duration entered | When the duration ends |
| Test Nose Light | Switches the nose light on for the duration entered | When the duration ends |
| Test Displays | Shows a vertical grating drifting toward the nose on the left display and a horizontal grating drifting up on the right display, for the duration entered, using the [display settings](#display-settings). The displays then show the device's status. | When the duration ends |
| Test Levers | Waits for each lever to be pressed, not necessarily together | When both levers have been pressed. Fails after 10 seconds. |
| Test IR | Waits for the nose poke beam to be broken | When the beam is broken. Fails after 10 seconds. |

* Output test durations are whole numbers from 1 to 10,000 ms, with a default of 1000 ms. *Test* is disabled while the duration is invalid, and while that test runs.
* Output tests pass when their duration ends, whether or not the hardware responded.
* *Test Displays* is disabled while the display settings are invalid.
* A test started during a session fails, and starting a session fails any running test.

The indicator beside each test is blue before the first run, orange while running, green when passed, and red when failed.

### Checking a Box

1. **Idle state.** With nothing touching the box, every input in *Input Status* is inactive.
2. **Water valve.** Set the duration on the *Test Water Delivery* row to `100` ms and click *Test*. Check the valve opens briefly, then increase the duration to measure flow. The valve stays open for the full duration.
3. **Outputs.** Run *Test Lever Lights*, *Test Nose Light*, and *Test Displays*, and watch the box to confirm each output.
4. **Inputs.** Run *Test Levers* and press each lever within 10 seconds. Run *Test IR* and break the nose poke beam within 10 seconds. *Input Status* also shows each press as it happens.

## Protocols

Creating, editing, saving, and loading protocols, what each setting does, and the protocol file.

A protocol holds a name, a session duration, and one stage. The stage defines a single training trial. A session runs the training trial, then an inter-trial interval, repeated until the session duration passes. Each protocol is saved as a JSON file and loaded into a device tab before a session.

### Creating or Editing a Protocol

Click *New Protocol* in the device tab's session controls to create a protocol, or *Edit Protocol* to change the loaded protocol. *New Protocol* is disabled while a protocol is loaded, and *Edit Protocol* is disabled while a session runs.

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/protocol-new.png" width="600" alt="The Create Task Protocol dialog for a new protocol, with the Stage 01 settings.">

A new protocol starts with a 60 minute session and the *Stage 01* preset. The sections below show each part of the editor.

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/protocol-header.png" width="600" alt="The top of the editor: Protocol Name set to Example Protocol, the Presets button, and Session Duration set to 60 minutes.">

| Field | Description | Default |
| --- | --- | --- |
| Protocol Name | The protocol's name, also used as the file name when saving. Must not be blank. | Empty |
| Session Duration | How long the session runs before it ends, in whole minutes, at least 1. | 60 min |

#### Presets

*Presets* replaces the stage with one of the five training stages, as a starting point. The protocol name and session duration are kept.

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/protocol-presets.png" width="600" alt="The Presets menu, listing Stage 01: No Visual Cue through Stage 05: Vertical and Horizontal Visual Cues, Correct Lever Press.">

| Preset | Stimulus | Correct Response | Bias Correction | Response and Retrieval | Inter-Trial Interval |
| --- | --- | --- | --- | --- | --- |
| Stage 01: No Visual Cue | None | None | Off | Unlimited | 20000 ms |
| Stage 02: No Visual Cue, Any Lever Press | None | Any Lever | On, 10 presses | Unlimited | 20000 ms |
| Stage 03: Visual Cue, Any Lever Press | Vertical Only | Any Lever | On, 10 presses | 2000 ms each | 3000 ms |
| Stage 04: Visual Cue, Correct Lever Press | Vertical Only | Corresponding Lever | Off | 2000 ms each | 3000 ms |
| Stage 05: Vertical and Horizontal Visual Cues, Correct Lever Press | Vertical and Horizontal | Corresponding Lever | Off | 2000 ms each | 3000 ms |

Every preset uses a 100 ms reward valve time, lever lights during the response when a lever press is required, the port light during the reward, *Show Stimulus* off, and no error timeout.

### The Trial

The editor shows the stage as the phases of one trial, in the order they run. A setting with an info icon shows a description when the pointer is over the icon.

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/protocol-help.png" width="600" alt="The description of Show Stimulus, shown over the Reward step while the pointer is on its info icon.">

Throughout the trial:

* A lick is a break of the nose poke beam, and the port light is the nose light.
* Each phase switches the lever lights and port light to its own settings when it starts.
* Every output is switched off and both displays are cleared when a trial starts and when it ends.
* Durations are in whole milliseconds. *Unlimited* waits indefinitely, and is saved as 0.

Every trial ends with either a reward or an error:

* **Reward:** the response was correct. The trial goes to [3a Reward](#3a-reward).
* **Error:** a wrong lever was pressed, no lever was pressed within the response duration, or, when the correct response is *None*, no lick came within the retrieval window. The displays are cleared, and the trial goes to [3b Error](#3b-error).

#### 1 Stimulus Onset

The trial starts with the stimulus and the go cue together.

| Field | File field | Options |
| --- | --- | --- |
| Stimulus Presentation | `stimulus` | *None* (`none`): nothing is shown, and the go cue marks onset. *Vertical Only* (`vertical_only`): vertical bars on one display, the other display blank. *Vertical and Horizontal* (`vertical_and_horizontal`): vertical or horizontal bars on one display, the other display blank. |

The display, and with *Vertical and Horizontal* the orientation, are chosen at random for each trial, each with equal probability and independently of earlier trials. With vertical bars, the corresponding lever is on the same side as the bars. With horizontal bars, it is on the opposite side. The gratings are described in [Stimuli](Device#stimuli).

Below the setting, a preview shows every presentation the stage can produce, all equally likely: what each display shows and which response is correct.

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/protocol-stimulus.png" width="600" alt="The Stimulus Onset step with Vertical and Horizontal selected. The preview shows four cases: vertical bars on the left with the left lever correct, vertical bars on the right with the right lever correct, horizontal bars on the left with the right lever correct, and horizontal bars on the right with the left lever correct.">

#### 2 Stimulus Response

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/protocol-response.png" width="600" alt="The Stimulus Response step with Any Lever selected, bias correction on with a threshold of 10, a 2000 ms response duration, and the lever lights on.">

| Field | File field | Description |
| --- | --- | --- |
| Correct Response | `response.accept` | *None* (`none`): no lever press is needed. The trial goes straight to the reward, and the lick is the response. *Any Lever* (`any_lever`): a press of either lever is rewarded. *Corresponding Lever* (`correct_lever`): only the lever indicated by the stimulus is rewarded, and the other lever is an error. |
| Enable Bias Correction | `response.bias_correction.enabled` | Available only with *Any Lever*. See [Bias Correction](#bias-correction). |
| Lever Press Threshold | `response.bias_correction.max_presses` | Shown while bias correction is on. The number of presses of one lever that triggers a correction. A whole number of at least 1. |
| Response Duration | `response.response_window_ms` | Shown unless the correct response is *None*. How long the subject has to press a lever, from the go cue. No press within that time is an error. |
| Enable Lights | `response.lever_lights`, `response.port_light` | Shown unless the correct response is *None*. The lights on during the stimulus onset and the response: *Lever Lights* and *Port Light*. |

The response is the first lever press that begins at or after the go cue. If both levers are pressed in the same display frame, the earlier press is the response.

##### Bias Correction

With *Any Lever* and bias correction on, the device counts the left and right lever presses from the start of each training trial to the end of the inter-trial interval after it, in every phase.

* When one lever has at least the threshold number of presses and the other does not, the next trial rewards only the other lever. The other lever is an error in that trial, as with *Corresponding Lever*.
* When both levers reach the threshold, or neither does, the next trial rewards either lever.
* Only one trial is corrected at a time. The corrected trial's own presses, and its interval's, are counted in the same way for the trial after it.
* The first trial of a session is not corrected.
* The stimulus display stays random, and does not depend on the required lever.

A corrected trial records its required lever as `correctChoice` (see [Trials Table](Session-Data#trials-table)), and the *Console* names each corrected trial and the presses that caused it.

#### 3a Reward

Runs after a correct response, or straight after stimulus onset when the correct response is *None*. The water valve opens at the start of the phase.

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/protocol-reward.png" width="600" alt="The Reward step with a 100 ms valve time, a 2000 ms retrieval window, the port light on, and Show Stimulus off.">

| Field | File field | Description |
| --- | --- | --- |
| Reward Valve Time | `reward.valve_time_ms` | How long the water valve is opened, in milliseconds. 1 to 10,000 ms. |
| Retrieval Window | `reward.retrieval_ms` | How long the subject has to lick the port, from the start of the reward. The phase ends at the first lick that begins after the reward starts, or when the window ends. When the correct response is *None*, the lick is the trial's response, and no lick within the window is an error. |
| Enable Lights | `reward.lever_lights`, `reward.port_light` | The lights on during the reward: *Lever Lights* and *Port Light*. |
| Show Stimulus | `reward.keep_stimulus` | Keeps the stimulus on the display until the reward ends. Otherwise the display is cleared when the lever is pressed. Available only with a stimulus and a lever response. |

The trial does not end until the water valve has closed.

#### 3b Error

Runs after an error instead of the reward. The switch in the step's header turns the error timeout on or off. While it is off, an error goes straight to the inter-trial interval.

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/protocol-error.png" width="600" alt="The Error step switched on, with an Interval Duration of 5000 ms.">

| Field | File field | Description |
| --- | --- | --- |
| On/Off switch | `error_timeout.enabled` | Whether an error is followed by the error timeout |
| Interval Duration | `error_timeout.duration_ms` | Shown while the error timeout is on. How long the timeout lasts, with every light off and the displays blank. Must be more than 0. |

#### 4 Inter-Trial Interval

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/protocol-iti.png" width="600" alt="The Inter-Trial Interval step with an Interval Duration of 3000 ms.">

| Field | File field | Description |
| --- | --- | --- |
| Interval Duration | `inter_trial_interval_ms` | The pause after the reward or error before the next trial starts, with every light off and the displays blank. |

The inter-trial interval is recorded as its own trial (see [Session Data](Session-Data)).

#### Setting Rules

Some combinations are not allowed. The editor adjusts the other settings when one is chosen:

* *Corresponding Lever* needs a stimulus, and can't be chosen while *Stimulus Presentation* is *None*. Choosing *None* while *Corresponding Lever* is selected switches the correct response to *Any Lever*.
* *Vertical and Horizontal* allows only *Corresponding Lever*, and selects it.
* Bias correction needs *Any Lever*. Choosing another correct response switches it off. The threshold is kept, or reset to 10 if it is not a whole number of at least 1.
* *Show Stimulus* is disabled without a stimulus or a lever response. While disabled it shows unchecked.

Settings that are hidden or disabled keep their values and are saved with the protocol, but have no effect.

### Saving a Protocol

Click *Save* to check the protocol and choose where to write it.

* A new protocol is saved to `<Protocol Name>.json` in the [protocol directory](#settings) by default. The characters `\ / : * ? " < > |` in the name are replaced with `_`.
* An edited protocol is saved to the file it was loaded from by default.
* The saved protocol is loaded into the device tab.

If any setting is invalid, nothing is saved and the problems are listed at the top of the editor.

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/protocol-errors.png" width="600" alt="The top of the editor after Save with an empty Reward Valve Time. A Protocol not saved message lists: Stage > Reward > Reward Valve Time: Must be a whole number.">

### Loading a Protocol

1. Click *Choose a protocol file...* in the device tab's session controls. A file dialog opens in the protocol directory.
2. Select a protocol file. The *Load Task Protocol* dialog shows its settings and the stimulus preview, and lists any errors.
3. Click *Confirm* to load it into the device tab. *Confirm* is enabled only for a valid protocol.

The loaded protocol is not kept when the dashboard closes.

### Protocol File

A protocol file is a JSON object. [shared/protocols/example.json](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/blob/main/shared/protocols/example.json) is an example. The whole object is sent to the device when a session starts, and saved with the session's data (see [Session Files](Session-Data#session-files)).

| Field | Description |
| --- | --- |
| `format` | Always `"bbox-protocol"` |
| `format_version` | Always `2` |
| `metadata.name` | Protocol Name. Required and not blank. |
| `metadata.description`, `metadata.author` | Optional text. The editor does not change them, and keeps them when saving. |
| `metadata.created_at`, `metadata.modified_at` | ISO 8601 times, set by the dashboard. `modified_at` is set on every save. |
| `metadata.dashboard_version` | The version of the dashboard that last saved the file |
| `session_duration_min` | Session Duration |
| `stage` | The stage settings, with the file fields listed in [The Trial](#the-trial) |

Every stage field is required. A file with an unknown field, a missing field, a value outside its range, or a combination not allowed by the [setting rules](#setting-rules) is reported as invalid when loaded.

## Running a Session

1. Start the device on the Pi (see [Starting the Device](Device#starting-the-device)).
2. Select the device and click *Connect* (see [Connecting](#connecting)). Run the [hardware tests](#hardware-tests) after any change to the box.
3. Enter the subject. It names the session's folder. Enter each subject the same way every time (see [Storage Location](Session-Data#storage-location)).
4. Load a protocol with *Choose a protocol file...* (see [Loading a Protocol](#loading-a-protocol)).
5. Check the [display settings](#display-settings).
6. Click *Start Session*.

*Start Session* is enabled when:

* The device is connected and runs the same version as the dashboard (see [Versions](#versions)).
* A protocol is loaded and a subject is entered.
* The display settings are valid.
* No session is running.

If the device does not start the session, the reason is shown in the *Console*. While a session runs, the subject and display settings cannot be changed, and *Edit Protocol* is disabled.

After the session, [copy the data](#copying-session-data), then [quit the device](Device#quitting-the-device).

### Monitoring a Session

While a session runs, the device's tab icon pulses green. *Session Statistics* shows:

| Row | Description |
| --- | --- |
| Trials | The number of completed training trials |
| Trial Time | Time since the active trial started |
| Active Trial | *Training*, *Inter-Trial Interval*, or *None* |
| Session Time | Time since the session started |
| Session | The session's folder on the device, `Subjects/<subject>/<date>/<number>` |

Click *Statistics* to open the session's plots (see [Statistics Plots](#statistics-plots)). *Input Status* shows the box's inputs and outputs as they change.

The device saves the session one trial at a time and runs the session on its own. If the dashboard disconnects, the session continues. Reconnect to see its progress.

### How a Session Ends

| Cause | Recorded end state |
| --- | --- |
| The session duration passes | `completed` |
| *Stop Session* is clicked | `stopped` |
| `Esc` is pressed on the Pi, or the device is quit from its terminal | `stopped` |
| A trial fails with an error. The error is shown in the *Console*. | `stopped` |
| The device cannot save a trial, for example when its storage is full. The error is shown in the *Console*. | `stopped` |

The end state is recorded as `SESSION_END_STATE` (see [Task Settings](Session-Data#task-settings)). The trial in progress is saved and marked as interrupted, except when the device cannot save a trial: that trial is lost, and the trials before it are kept.

If the Pi loses power or the device crashes, the trial in progress is lost and earlier trials are kept. The outputs, including the water valve, can stay on until the device is started again or the Pi is powered off.

## Statistics Plots

What each plot in the dashboard's *Statistics* dialog shows, and how it is calculated.

### Overview

Click *Statistics* under *Session Statistics* in the device tab. It is enabled once the device has reported a session, and the plots update as each trial ends.

The plots show the device's current or last session. They are kept if the dashboard disconnects, and filled in again when it reconnects, as the device resends the session's trials. They are replaced when the device starts a new session. Earlier sessions cannot be opened in the dashboard. Their data is in the [session data](Session-Data). The screenshots below show an example session with the *Stage 04* preset.

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/statistics.png" width="800" alt="The Statistics dialog with all eight plots for a 60-trial example session.">

The row above the plots shows:

* *Trials*: the number of training trials plotted. This includes a trial cut short by the session ending, which the device's `NTRIALS` count leaves out (see [Task Settings](Session-Data#task-settings)).
* *Rewards*: the number of trials in which water was delivered, and *Valve Time Requested*: the total valve opening time of those rewards.
* *Event plots, latest trials*: how many of the latest trials the *Lick Events* and *Lever Press Events* plots show: 5, 10 (the default), 20, or all.
* *Running* while the device is connected and running the session, otherwise *Stopped*.

*Save Plot* saves a plot as shown, as a PNG named `<subject>_<date>_<number>_<plot>.png`.

### Definitions

The plots use these definitions:

| Term | Meaning |
| --- | --- |
| Trial | A training trial, numbered from 1 in the order it ran. Inter-trial intervals are not counted, except in the reward count and the event plots. |
| Correct | The trial was rewarded. Every other trial is an error, including one with no response and one cut short by the session ending. |
| Stimulus side | The display the stimulus was shown on. Blue marks left-stimulus trials and orange right-stimulus trials. Trials without a stimulus appear only in the *Overall* values. |
| Reaction time | Seconds from trial onset to the response: the lever press, or the lick when the correct response is *None*. A trial without a response has no reaction time and is left out of the reaction time plots. The data files' `response_time` is measured from the go cue instead (see [Values and Timebase](Session-Data#values-and-timebase)). |
| Lick | A break of the port's nose poke beam |

### Accuracy by Trial

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/statistics-accuracy.png" width="530" alt="Accuracy by Trial: a grey line of cumulative accuracy with dots colored by stimulus side, and a violet line of accuracy over the last 20 trials.">

The grey line is the accuracy over every trial so far: correct trials divided by trials, up to and including each trial. Each dot is colored by that trial's stimulus side. The violet line is the accuracy over the latest 20 trials, or fewer at the start of the session.

### Averaged Accuracy

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/statistics-accuracy-average.png" width="530" alt="Averaged Accuracy: bars for Overall, Left Stimulus, and Right Stimulus.">

Correct trials divided by trials, for every trial, left-stimulus trials, and right-stimulus trials.

### Reaction Time by Trial

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/statistics-reaction-time.png" width="530" alt="Reaction Time by Trial: each trial's reaction time as a dot colored by stimulus side, joined by a grey line.">

Each trial's reaction time, with dots colored by stimulus side. Trials without a response have no point.

### Averaged Reaction Time

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/statistics-reaction-time-average.png" width="530" alt="Averaged Reaction Time: bars for Overall, Left Stimulus, and Right Stimulus.">

The mean reaction time for every trial, left-stimulus trials, and right-stimulus trials.

### Trial Outcomes

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/statistics-outcomes.png" width="530" alt="Trial Outcomes: stacked bars of Correct, Wrong Choice, No Response, and Interrupted trials for Overall, Left Stimulus, and Right Stimulus.">

The number of trials with each outcome, stacked, for every trial and for each stimulus side. Each trial has the first outcome that applies:

1. *Correct*: the trial was rewarded.
2. *Interrupted*: the session ended during the trial.
3. *Wrong Choice*: a lever was pressed that was not rewarded.
4. *No Response*: no lever was pressed in time, or no lick came in time when the correct response is *None*.

### Trial Rate and Rewards

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/statistics-trial-rate-rewards.png" width="530" alt="Trial Rate and Rewards: trials per minute over the last 5 minutes on the left axis, and the running number of rewards on the right axis, against session time in minutes.">

Plotted against minutes from the start of the session:

* *Trials per Minute (last 5 min)*: at the end of each trial, the number of trials that ended in the last 5 minutes, divided by 5. Before 5 minutes have passed, it divides by the time since the session started.
* *Rewards*: the running number of rewarded trials, on the right axis.

### Lick Events and Lever Press Events

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/statistics-lick-events.png" width="530" alt="Lick Events: one row per trial with black ticks for licks, a dashed line at trial onset, turquoise reward retrieval periods, and grey inter-trial intervals.">

<img src="https://raw.githubusercontent.com/Brain-Development-and-Disorders-Lab/bbox_controller/main/docs/images/dashboard/statistics-lever-press-events.png" width="530" alt="Lever Press Events: one row per trial with blue ticks for left lever presses and orange ticks for right lever presses, with the same shading as Lick Events.">

One row per trial, the earliest at the top. Each tick is the start of a lick (black), a left lever press (blue), or a right lever press (orange), in seconds from trial onset, shown by the dashed line. Events during the inter-trial interval after a trial are shown in that trial's row.

* Turquoise shading is the reward retrieval period. It runs from water delivery until the lick or the end of the retrieval window, or until the water valve closes if that is later.
* Grey shading is the inter-trial interval.
* The time axis runs from 0.5 s before onset to the end of the longest trial shown, including its interval.

## Copying Session Data

Click *Sync Data* under *Device Information* while connected to a device. The device sends every file the dashboard computer does not already have, and the dashboard saves each one to the same path under its [data directory](#settings).

* A file whose path already exists in the data directory is skipped, and is never overwritten. A file that changed on the device after it was copied is not copied again.
* The session being recorded is skipped. Run *Sync Data* again once it ends.
* A sync stops if the device sends nothing for 30 seconds, if the files are not written within 30 seconds of the device finishing, or if the device disconnects. Files already written are kept, and running *Sync Data* again copies the rest.
* Only one sync per device can run at a time.
* Neither the device nor the dashboard deletes files. The device keeps every session until it is deleted from `~/bbox_data` by hand. Its free storage when the dashboard connected is shown under *Device Information*.

*Sync Data* opens a dialog that shows:

* The data directory the files are copied to, with *Open Folder* to open it.
* A progress bar of files received out of the files the device listed.
* Each session in the sync (`<subject>/<date>/<number>`), as *Waiting*, the number of files received, or complete. Files outside a session folder are grouped as *Other files*.
* The session being recorded, if it was skipped.
* When the sync ends: the number of files copied and the sessions they came from, the number already in the data directory (not replaced), any files that could not be written or were listed but not received, or the reason the sync failed.

The summary covers only the files in this sync. The dialog can be closed only once the sync has ended.

## Troubleshooting

Messages logged by the device, shown in the *Console*, are listed in [Troubleshooting](Device#troubleshooting) on the device page.

| Message or symptom | Cause and fix |
| --- | --- |
| *Connection Error* notification | The device is not running, the dashboard computer is not on the lab network, or the address or port is wrong. If `<hostname>.local` does not connect, use the IP address shown on the device's displays. |
| *Device stopped responding* | The device stopped replying to the dashboard. Check it is running and connected to the router, then connect again. |
| *Version Mismatch* under *Device Information* | The device and dashboard are different versions. Install the same release on both (see [Updating](Installation#updating)). |
| *Edit* is disabled for a device | The device is connected. Disconnect it first. |
| *Start Session* is disabled | A condition in [Running a Session](#running-a-session) is not met. |
| A session does not start | The device rejected it. The reason is in the *Console*. |
| *Device stopped responding during sync* | No message arrived from the device for 30 seconds. Files already written are kept. Run *Sync Data* again to copy the rest. |
| *Files were not written to the data directory in time* | The files were not written within 30 seconds of the device finishing. Files already written are kept. Run *Sync Data* again to copy the rest. |
| The sync dialog says a session is still being recorded | The session being recorded is not copied. Run *Sync Data* again once it ends. |
| *Could not load settings, using defaults: ...* or *Could not load devices: ...* at startup | The file was invalid. It was renamed with an `.invalid-<timestamp>` suffix in the same folder, and the defaults or an empty device list are used. |
| *Could not save devices: ...* | The device list could not be written. Check the devices directory in [Settings](#settings). |
| *Could not save plot: ...* | The plot image could not be written to the chosen location. |
| The devices directory cannot be changed | A device is connected. Disconnect every device first. |

## Architecture

The dashboard application in `dashboard/`. How it connects to devices is in [Overview](Home#overview), the source layout and extension points in [dashboard/README.md](https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/blob/main/dashboard/README.md), and building in [Building and Releasing](Building-and-Releasing).

### Processes

| File | Process | Responsibility |
| --- | --- | --- |
| `main.js` | Electron main | WebSocket connections, message validation, data sync, file dialogs, settings and device list storage, the latest release check |
| `preload.js` | Preload | Exposes `window.dashboardAPI` through `contextBridge` |
| `src/` | Renderer | React UI with Blueprint components |

The window uses `contextIsolation: true` and `nodeIntegration: false`. In development (`NODE_ENV=development`) it loads `http://localhost:5173` with developer tools open. Otherwise it loads `dist/index.html`.

#### IPC

Commands from the renderer use `ipcRenderer.send` (connect, disconnect, device commands) or `ipcRenderer.invoke` (data sync, file dialogs, settings, device list). Device events reach the renderer on these channels, each exposed as a subscription function that returns an unsubscribe function:

| Channel | Source |
| --- | --- |
| `device-update` | Connection opened, closed, or failed |
| `device-info` | `device_info` |
| `device-log` | `log` |
| `device-test-state` | `test_state` |
| `device-input-state` | `input_state` |
| `device-session-state` | `session_state`, with `received_at` added on arrival |
| `device-data-sync-progress` | `data_sync_started`, as `started` with the data directory, and each `data_file` once written, as `file` with its status (`written`, `skipped`, or `failed`). Only for a sync this dashboard requested. |
| `device-trial-record` | `trial_record`, with `states`, `events`, and the trials table columns used by the statistics plots (`trialNum`, `trialType`, `intervals_0`, `intervals_1`, `response_times`, `feedbackType`, `choice`, `stimSide`, `rewardValveTime`, `interrupted`) |

`main.js` ignores `input_event` messages, which the dashboard does not use. Of the `session_state` statistics, only `n_trials` is checked and forwarded. An `input_state` message with an unknown channel, or a `session_state` whose `session_path` is not `Subjects/<subject>/<date>/<number>` or empty, is dropped.

`dataDirectoryOpen` opens the data directory setting in the file manager. The path is read by the main process, not passed from the renderer.

`updateCheck` requests the latest release from GitHub, and `releasePageOpen` opens its page (see [Latest Release](#latest-release)).

`plotSave` shows a save dialog for a plot image and writes the PNG. The dialog starts in the session's folder under the data directory. The folder is not created.

The full API is typed as `DashboardAPI` in `types/index.d.ts`.

### Interface

| Component | Function |
| --- | --- |
| `App.tsx` | Device list, *Device Information* panel, Connect/Disconnect/Sync Data buttons, one tab per device. Holds all device state. |
| `DeviceEditDialog` | Add, edit, or remove a device |
| `DisplaySettingsDialog` | Edit a device's [display settings](#display-settings). Defaults, ranges, validation, and display sizes are in `src/lib/display.ts`. |
| `SettingsDialog` | Data, protocol, and devices directories |
| `DataSyncDialog` | Starts a data sync and shows its progress by session, the data directory, and a summary. Sessions are grouped in `src/lib/dataSync.ts`. See [Copying Session Data](#copying-session-data). |
| `DeviceTab` | Session controls, Input Status, Test Status, Session Statistics, and Console for one device. Holds the current session's trial records. |
| `StatisticsDialog` | The eight session plots, drawn with Chart.js. Measures are computed in `src/lib/statistics.ts`. |
| `ProtocolLoadDialog` | Read-only review of a protocol file before it is loaded |
| `ProtocolEditDialog` | Create or edit a protocol |
| `StageSummary`, `StimulusPreview`, `DurationInput` | The read-only stage view in the load dialog, the possible-trials preview shared by both protocol dialogs, and the duration field with *Unlimited* in the editor |
| `UpdateStatus` | The dashboard's version at the bottom of the device list, and *Update Available* when a newer release exists. Clicking it opens the release page. |
| `StatusIndicator`, `ErrorCallout`, `EmptyState`, `LabeledRow`, `DialogActions` | Shared display components. `LabeledRow` is a bold label and its value. `DialogActions` is a dialog's Cancel and confirm buttons. |

### Version Checks

The dashboard's version and commit are in `src/lib/version.ts`. The commit is set at build time and is not shown, see [Commit](Building-and-Releasing#commit).

#### Version Match

The device reports its version in `device_info`, and the dashboard compares it with its own (see [Versions](#versions)). *Start Session* is also disabled until `device_info` arrives. The device checks `dashboard_version` in `session_start` as well (see [Session Lifecycle](Device#session-lifecycle)).

#### Latest Release

`main.js` requests `https://api.github.com/repos/Brain-Development-and-Disorders-Lab/bbox_controller/releases/latest` at startup and every 6 hours, and returns only the release's version, its `tag_name` without the leading `v`. `App.tsx` compares it with the dashboard's version using `semver`. GitHub's latest release excludes drafts and pre-releases. Requests have a 10 second timeout, and GitHub allows 60 an hour for each IP address.

When the release is newer, `UpdateStatus` and *Device Information* show *Update Available* (see [Versions](#versions)). With a version mismatch, only the mismatch is shown.

A failed request is logged by the main process, and the previous result is kept. The dashboard and device work without the check.

### Protocol Editor

Protocol files are parsed, validated, and written in `src/lib/protocol.ts` with Zod. The settings, their rules, and the file fields are described in [Protocols](#protocols).

* The schemas reject unknown fields at every level. `created_at` and `modified_at` are ISO 8601 datetimes.
* `STAGE_PRESETS` holds the five presets. `LABELS` holds the setting labels used by the editor, the load dialog's summary, and validation messages.
* `STEPS` holds each trial phase's number, title, and `description`, shown under the step's heading. An empty description shows nothing.
* `HELP_MESSAGES` holds the info icon text for each setting. A setting with an empty message shows no icon.
* *Unlimited* in `DurationInput` sets the value to 0, and a field set to 0 shows as *Unlimited*.
* Saving sets `modified_at` and `dashboard_version`. The editor does not change `metadata.description` or `metadata.author`.

`ProtocolEditDialog` applies the [setting rules](#setting-rules) as settings change. The device's own checks are in [Protocol Parsing](Device#protocol-parsing).

### Device List

A device entry is an `id` (a random UUID), a `name`, `network.host` and `network.port`, and optional `displaySettings`. Connection status and device information are runtime state and are not stored.

The address and port rules are in [Adding a Device](#adding-a-device). A device can be edited or removed only while disconnected.

#### Connection

Status is `disconnected`, `connecting`, `connected`, or `disconnecting`. Connecting to a device that already has a socket closes the old socket first. Connection errors and successful connections are shown as notifications.

* A connection that does not open within 5 seconds fails.
* While connected, the dashboard pings the device every 5 seconds. A connection with no reply before the next ping is closed with the error *Device stopped responding*.
* *Disconnect* destroys the socket if the device has not completed the close within 5 seconds.

### Statistics Measures

The *Statistics* dialog plots the session from the device's `trial_record` messages. The device sends raw data, and the dashboard computes every measure in `src/lib/statistics.ts`. Each plot and its definitions are described in [Statistics Plots](#statistics-plots).

The measures use these `trial_record` fields:

| Measure | Fields |
| --- | --- |
| Training trial | `trialType` `training`, sorted by `trialNum` |
| Correct | `feedbackType` 1 |
| Outcome | *Correct* (`feedbackType` 1), otherwise *Interrupted* (`interrupted`), otherwise *Wrong Choice* (`choice` −1 or 1), otherwise *No Response* |
| Rewarded | `rewardValveTime` above 0, in a trial of any type |
| Stimulus side | `stimSide` |
| Reaction time | `response_times − intervals_0`. Every trial has an onset, whatever the stage's settings. With a stimulus, this includes the time from trial onset to the stimulus's presentation (`stimOn_times − intervals_0`). |
| Trial rate | `intervals_1` of each training trial |
| Event plots | `nose_poke_on`, `left_lever_on`, and `right_lever_on` in `events`, the `reward_retrieval` entries in `states`, and the interval trial numbered directly after each training trial |

The records are kept by `trialNum`, and a record replayed on connection replaces the record with the same `trialNum`. They are kept across reconnections and replaced when `session_state` reports a different, non-empty `session_path`. A device that restarted reports an empty path, and the last session's plots are kept.

### Data Sync Messages

1. The dashboard lists every file under `<data directory>/Subjects/`, as paths relative to the data directory.
2. It sends `data_sync` with that list as `exclude`.
3. The device lists every file under its data root in sorted order and skips those named in `exclude` and those inside the session being recorded (logged as `[Storage] Skipping <folder> until its session ends`). It sends `data_sync_started` listing the remaining files and the skipped session, then sends the files from the main loop, one per frame, each as a `data_file` message containing the whole file as a string, then sends `data_sync_complete`. A `data_sync` received while one is in progress restarts it with the new `exclude` list.
4. The dashboard writes each file to the same relative path under its data directory, as `<file>.part` renamed to `<file>` once written. It rejects paths that resolve outside the data directory and never overwrites an existing file. A `.part` file left by an interrupted write is replaced by the next sync.
5. The dashboard shows the sync in a dialog (see [Copying Session Data](#copying-session-data)).

* The dashboard abandons the sync if 30 seconds pass without a message from the device, if its files are not written within 30 seconds of `data_sync_complete`, or if the device disconnects. Files written after a sync is abandoned are kept but not reported.
* `data_sync_started`, `data_file`, and `data_sync_complete` messages go to every connected dashboard, which ignore ones they did not request.
* A file that cannot be read is logged and skipped. Bytes that are not valid UTF-8 are replaced with U+FFFD.

### Stored Files

| File | Location | Notes |
| --- | --- | --- |
| `settings.json` | Electron `userData` folder | `dataDirectory`, `protocolDirectory`, `devicesDirectory`, all absolute paths. Missing keys take their defaults. Re-read on every use. |
| `devices.json` | `devicesDirectory` | `{ "devices": [{ id, name, network: { host, port }, displaySettings }] }`. Without `displaySettings`, the defaults are used. |
| Protocol files | `protocolDirectory` by default | Any location can be chosen in the file dialogs |
| Synced data | `dataDirectory` | Same layout as the device's data root |

Defaults for the three directories are in [Settings](#settings).

* `settings.json` and `devices.json` are written to a `.tmp` file and then renamed into place.
* If either file fails to parse or validate, it is renamed with an `.invalid-<timestamp>` suffix and the defaults (or an empty device list) are used.
* Changing `devicesDirectory` is refused while any device is connected (see [Settings](#settings)). The old copy of `devices.json` is left in place.
* *Reset to Defaults* restores the default directories, except `devicesDirectory` while it is locked.
* The protocol directory is created, if it does not exist, before the file dialog for opening or saving a protocol is shown.
