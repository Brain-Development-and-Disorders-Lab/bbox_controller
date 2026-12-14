# Dashboard Workflows

How to add a device, set up its displays, and create a stage in the dashboard, with each field of the *Add Device*, *Display Settings*, and *Create Task Protocol* dialogs explained. The plots in the *Statistics* dialog are described in [Statistics Plots](statistics-plots.md). The remaining controls are described in [dashboard/README.md](../dashboard/README.md#using-the-dashboard).

## Adding a Device

Click *Add Device* at the top of the device list.

<img src="images/dashboard/device-add-window.png" width="800" alt="The dashboard with no devices added and the Add Device dialog open over it.">

| Field | Description | Default |
| --- | --- | --- |
| Device Name | The name shown in the device list and on the device's tab. Any text except blank. | Empty |
| Device Address | The device's hostname, such as `bbox-1.local`, or its IP address. Use the address shown on the device's displays. A device running on the same computer uses `localhost`. | `localhost` |
| Device Port | The port the device listens on, from 1 to 65535. | `8765` |

<img src="images/dashboard/device-add-filled.png" width="340" alt="The Add Device dialog with the name Box 1, the address bbox-1.local, and the port 8765.">

A field with an invalid value shows a message under it, and *Add* stays disabled until every field is valid. A hostname is made of letters, digits, and `-`, in parts separated by `.`, such as `bbox-1.local`. Each part is 1 to 63 characters and cannot start or end with `-`.

<img src="images/dashboard/device-add-invalid.png" width="340" alt="The Add Device dialog with the address bbox 1 and an empty port. Messages under both fields describe the valid values, and Add is disabled.">

Two devices cannot share an address and port. Addresses are compared ignoring case, and `localhost` and `127.0.0.1` count as the same address.

<img src="images/dashboard/device-add-duplicate.png" width="340" alt="The Add Device dialog for Box 2 with the address and port of Box 1. A message says they are already used by Box 1, and Add is disabled.">

Click *Add* to save the device. Devices are saved in `devices.json` and loaded when the dashboard starts. Click *Select* in the device list to show the device's information and its tab.

<img src="images/dashboard/device-selected.png" width="800" alt="The dashboard with Box 1 selected. The left panel shows its name, address, and Disconnected status with the Connect button. The right panel shows the device tab.">

### Editing or Removing a Device

Click *Edit* in the device list. The dialog has the same fields, and *Remove* deletes the device after a confirmation. *Edit* is enabled only while the device is disconnected.

<img src="images/dashboard/device-edit.png" width="340" alt="The Edit Device dialog for Box 1, with Remove at the bottom left and Cancel and Save at the bottom right.">

## Configuring the Displays

Click *Display Settings* in the device tab's session controls. The settings belong to the device, are saved with it in `devices.json`, and are sent to it when a session or the display test starts. They are read-only while a session runs.

<img src="images/dashboard/display-window.png" width="800" alt="The device tab with the Display Settings dialog open over it.">

<img src="images/dashboard/display-default.png" width="560" alt="The Display Settings dialog with the default settings.">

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

The pixel values in the dialog are for a display 1920 pixels wide. The device uses each display's actual width.

### Invalid Settings

Each invalid setting is listed in red at the bottom of the dialog, and *Save* stays disabled until all are corrected. In this example, a 30° radius does not fit on the left display at 25 cm with a 2° border.

<img src="images/dashboard/display-invalid.png" width="560" alt="The Display Settings dialog with a 2 degree white border and a 30 degree left radius. A message says the radius exceeds the maximum of 28.6 degrees at 25 cm, and Save is disabled.">

*Reset to Defaults* restores the defaults in the dialog. They are saved only when *Save* is clicked.

## Creating a Stage

A protocol file holds a name, a session duration, and one stage. The stage defines a single trial, which is repeated for the length of the session. Click *New Protocol* in the device tab's session controls to create one, or *Edit Protocol* to change the loaded protocol. *New Protocol* is disabled while a protocol is loaded, and *Edit Protocol* is disabled while a session runs.

<img src="images/dashboard/protocol-new.png" width="600" alt="The Create Task Protocol dialog for a new protocol, with the Stage 01 settings.">

The sections below show each part of the editor separately.

<img src="images/dashboard/protocol-header.png" width="600" alt="The top of the editor: Protocol Name set to Example Protocol, the Presets button, and Session Duration set to 60 minutes.">

| Field | Description | Default |
| --- | --- | --- |
| Protocol Name | The protocol's name, also used as the file name when saving. Must not be blank. | Empty |
| Session Duration | How long the session runs before it ends, in whole minutes. | 60 min |

### Presets

*Presets* replaces the stage with one of the five training stages, as a starting point. The protocol name and session duration are kept.

<img src="images/dashboard/protocol-presets.png" width="600" alt="The Presets menu, listing Stage 01: No Visual Cue through Stage 05: Vertical and Horizontal Visual Cues, Correct Lever Press.">

| Preset | Stimulus | Correct Response | Bias Correction | Response and Retrieval | Inter-Trial Interval |
| --- | --- | --- | --- | --- | --- |
| Stage 01: No Visual Cue | None | None | Off | Unlimited | 20000 ms |
| Stage 02: No Visual Cue, Any Lever Press | None | Any Lever | On, 10 presses | Unlimited | 20000 ms |
| Stage 03: Visual Cue, Any Lever Press | Vertical Only | Any Lever | On, 10 presses | 2000 ms each | 3000 ms |
| Stage 04: Visual Cue, Correct Lever Press | Vertical Only | Corresponding Lever | Off | 2000 ms each | 3000 ms |
| Stage 05: Vertical and Horizontal Visual Cues, Correct Lever Press | Vertical and Horizontal | Corresponding Lever | Off | 2000 ms each | 3000 ms |

Every preset uses a 100 ms reward valve time, lever lights during the response when a lever press is required, the port light during the reward, *Show Stimulus* off, and no error timeout.

### Trial Design

The stage is shown as the phases of one trial, in the order they run. A setting with an info icon shows a description when the pointer is over the icon.

<img src="images/dashboard/protocol-help.png" width="600" alt="The description of Show Stimulus, shown over the Reward step while the pointer is on its info icon.">

#### 1 Stimulus Onset

| Field | Options |
| --- | --- |
| Stimulus Presentation | *None*: nothing is shown. *Vertical Only*: vertical bars on one display, chosen at random each trial, with the other display blank. *Vertical and Horizontal*: vertical or horizontal bars, chosen at random, on one display chosen at random, giving four equally likely cases. |

Below the setting, a preview shows every case the stage can produce, equally likely: what each display shows and which response is correct. With vertical bars, the correct lever is on the same side as the bars. With horizontal bars, it is on the opposite side.

<img src="images/dashboard/protocol-stimulus.png" width="600" alt="The Stimulus Onset step with Vertical and Horizontal selected. The preview shows four cases: vertical bars on the left with the left lever correct, vertical bars on the right with the right lever correct, horizontal bars on the left with the right lever correct, and horizontal bars on the right with the left lever correct.">

#### 2 Stimulus Response

<img src="images/dashboard/protocol-response.png" width="600" alt="The Stimulus Response step with Any Lever selected, bias correction on with a threshold of 10, a 2000 ms response duration, and the lever lights on.">

| Field | Description |
| --- | --- |
| Correct Response | *None*: no lever press is needed, and the trial goes straight to the reward. *Any Lever*: a press of either lever is rewarded. *Corresponding Lever*: only the lever indicated by the stimulus is rewarded, and the other lever is an error. |
| Enable Bias Correction | Available only with *Any Lever*. When one lever has been pressed at least the threshold number of times during a trial and its inter-trial interval, and the other lever has not, the next trial rewards only the other lever. Only that one trial is corrected. |
| Lever Press Threshold | Shown while bias correction is on. The number of presses of one lever that triggers a correction. A whole number of at least 1. |
| Response Duration | Shown unless the correct response is *None*. How long the subject has to press a lever, in milliseconds. No press within that time is an error. *Unlimited* waits indefinitely. |
| Enable Lights | Shown unless the correct response is *None*. The lights on during stimulus onset and the response: the *Lever Lights* and the *Port Light*. |

Some combinations are not allowed, and the editor adjusts the other settings when one is chosen:

* *Corresponding Lever* needs a stimulus, and can't be chosen with *None*. Choosing *None* while *Corresponding Lever* is selected switches it to *Any Lever*.
* *Vertical and Horizontal* allows only *Corresponding Lever*, and selects it.
* Choosing a correct response other than *Any Lever* switches bias correction off.

#### 3a Reward

Runs after a correct response, or straight after stimulus onset when the correct response is *None*.

<img src="images/dashboard/protocol-reward.png" width="600" alt="The Reward step with a 100 ms valve time, a 2000 ms retrieval window, the port light on, and Show Stimulus off.">

| Field | Description |
| --- | --- |
| Reward Valve Time | How long the water valve is opened, in milliseconds. 1 to 10,000 ms. |
| Retrieval Window | How long the subject has to lick the port after the reward, in milliseconds. *Unlimited* waits indefinitely. When the correct response is *None*, the lick is the trial's response, and no lick within the window is an error. |
| Enable Lights | The lights on during the reward: the *Lever Lights* and the *Port Light*. |
| Show Stimulus | Keeps the stimulus on the display during the reward. Otherwise the display is cleared when the lever is pressed. Available only with a stimulus and a lever response. |

#### 3b Error

Runs after an error instead of the reward. The switch in the header turns the error timeout on or off. While it is off, an error goes straight to the inter-trial interval.

| Field | Description |
| --- | --- |
| Interval Duration | Shown while the error timeout is on. How long the timeout lasts, in milliseconds, with every light off and the displays blank. Must be more than 0. |

<img src="images/dashboard/protocol-error.png" width="600" alt="The Error step switched on, with an Interval Duration of 5000 ms.">

#### 4 Inter-Trial Interval

<img src="images/dashboard/protocol-iti.png" width="600" alt="The Inter-Trial Interval step with an Interval Duration of 3000 ms.">

| Field | Description |
| --- | --- |
| Interval Duration | The pause after the reward or error before the next trial starts, in milliseconds, with every light off and the displays blank. |

Settings that are hidden or disabled keep their values and are saved with the protocol, but have no effect.

### Saving

Click *Save* to check the protocol and choose where to write it. New protocols are saved to `<Protocol Name>.json` in the protocol directory by default, and edited protocols to the file they were loaded from. The saved protocol is loaded into the device tab.

If any setting is invalid, nothing is saved and the problems are listed at the top of the editor.

<img src="images/dashboard/protocol-errors.png" width="600" alt="The top of the editor after Save with an empty Reward Valve Time. A Protocol not saved message lists: Stage > Reward > Reward Valve Time: Must be a whole number.">

Validation rules and the editor's behavior are described in [Protocols](protocols.md), and the file format in [shared/README.md](../shared/README.md#protocol-files).
