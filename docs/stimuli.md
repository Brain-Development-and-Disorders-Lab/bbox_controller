# Stimuli

The device shows sinusoidal and square-wave gratings, each in a circular patch centered on a display. Sizes are in degrees of visual angle at the subject's eye. The grating code is in `device/src/display/grating.{h,cpp}`, and `DisplayManager` draws it.

## Display Settings

The display settings are fixed for a session. They are edited in the *Display Settings* dialog, opened from the device tab's session controls. They are saved with the device in `devices.json`, and sent with `session_start` and `test_displays` as `display_settings`. The dialog is read-only while a session runs.

| Field | Label | Unit | Scope | Range | Default |
| --- | --- | --- | --- | --- | --- |
| `eye_distance_cm` | Eye-to-Screen Distance | cm | `left` and `right` | 5 to 60 | 25 |
| `radius_deg` | Stimulus Radius | ° | `left` and `right` | 0.5 to 32 | 20 |
| `brightness_percent` | Brightness | % | Both displays | 0 to 100 | 50 |
| `border_width_deg` | Border Width | ° | Both displays | 0 to 5, 0 for no border | 0 |
| `border_color` | Border Color | | Both displays | `black` or `white` | `black` |

```json
{
  "left": { "eye_distance_cm": 25, "radius_deg": 20 },
  "right": { "eye_distance_cm": 25, "radius_deg": 20 },
  "brightness_percent": 50,
  "border_width_deg": 0,
  "border_color": "black"
}
```

* The eye distance is measured from the eye, perpendicular to the display's center.
* The radius plus the border must fit on the display: at most `atan(display height / 2 / eye_distance_cm) - border_width_deg`.
* The dialog shows each display's pixels per degree, circle diameter, and maximum radius, and the largest change from the background a grating can make. It lists invalid settings and saves only valid ones. Invalid settings in `devices.json` disable *Start Session* and the display test.
* The device checks the same ranges. A message with invalid settings is logged as `[Networking] Invalid message for command "<command>": <reason>` and dropped.

The display size is `kDisplayWidthCm` × `kDisplayHeightCm` (52.7 × 29.6 cm) in `grating.h`, mirrored by `DISPLAY_SIZE_CM` in `dashboard/src/lib/display.ts`. The dashboard's readouts assume 1920 pixels across (`DISPLAY_WIDTH_PX`). The device uses each display's actual output width. The display size and the 1920 pixel width are placeholder values.

## Gratings

A trial shows a grating with `TrialContext::showGrating(side, grating)` and removes it with `clearDisplays()`. `Grating` fields:

| Field | Values | Default |
| --- | --- | --- |
| `motion` | `Drift`, `Counterphase` | `Drift` |
| `orientation` | `Vertical`, `Horizontal` | `Vertical` |
| `direction` | `Forward`, `Backward` (vertical), `Up`, `Down` (horizontal) | `Forward` |
| `spatial_frequency_cpd` | 0 to 0.8 cycles per degree | 0.04 |
| `temporal_frequency_hz` | 0 to 15 Hz | 2 |
| `contrast` | 0 to 1 | 1 |
| `phase_deg` | Any finite value | 0 |
| `wave` | `Sine`, `Square` | `Sine` |

`showGrating()` throws `std::invalid_argument` for a value outside these ranges, or a direction that does not apply to the orientation.

### Output

With `G = brightness_percent / 100` and `A = min(G, 1 - G)`, each pixel inside the circle is `G + contrast · A · s`, as an output level from 0 to 255. `u` is the pixel's offset from the display's center along the carrier axis (x for vertical bars, y for horizontal bars), with +u in the grating's `direction`. `k = 2π · spatial_frequency_cpd / px_per_deg`, and `φ = 2π · temporal_frequency_hz · n / refresh rate`, where `n` counts frames from 0 at the first frame showing the grating.

| `motion` | `s` |
| --- | --- |
| `Drift` | `sin(k·u − φ + phase)` |
| `Counterphase` | `sin(k·u + phase) · sin(φ)` |

A square wave replaces the spatial `sin` with 1 where it is zero or positive and −1 where it is negative. A spatial frequency of 0 flickers the whole patch.

Output levels are not gamma corrected. `brightness_percent` and `contrast` are proportions of the pixel value range, not of luminance. Every device uses the same display model.

* Forward is toward the subject's nose: +x on the left display and −x on the right display.
* The background is `G` everywhere outside the patch and border, and on a display with no grating. Between sessions and display tests the displays are black and show the device's status.
* The border is drawn outside the circle only while a grating is shown.
* The refresh rate is the primary display's, read when the displays open, and is logged as `[Display] Opened N display(s), refreshing at R Hz`.

### Drawing

The carrier varies along one axis. Each frame the device computes one row (vertical bars) or column (horizontal bars) of levels on the CPU, uploads it to a texture, and stretches it across the patch with nearest-neighbor scaling. A mask texture drawn over it holds the border and background outside the circle. Both are created when the session or display test starts. If they cannot be created, `[Display] Failed to create the grating patch` is logged and the session or display test does not start. Pixels are inside the circle or border by the distance of their centers from the display's center.

Only the primary display uses VSync (see [Device Architecture](device-architecture.md#components)). The secondary display presents without waiting for its refresh, and a drifting grating on it can tear.

## Display Test

`test_displays` shows a vertical grating drifting forward on the left display and a horizontal grating drifting up on the right display, using the display settings sent with it and the defaults above for every other value. At the end of its duration both displays return to black.

## Recording

* The task settings file records `DISPLAY`: `settings` (the display settings), `refresh_hz`, and `geometry` with `px_per_deg`, `radius_px`, and `border_px` for each display, or `null` for a display that is not open. See [Data](data.md#task-settings).
* Each grating shown is a `Stimuli` entry with `action` `grating` and the full `grating`. See [Data](data.md#task-data).
