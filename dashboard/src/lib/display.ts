// Display settings for grating stimuli, sent to the device with `session_start` and `test_displays`. The device checks
// the same ranges in `parseDisplaySettings()` in `device/src/display/grating.cpp`.

// Custom types
import { DisplaySettings } from "../../types";

// Placeholder values for each display: active area in centimeters and width in pixels. The size mirrors
// `kDisplayWidthCm` and `kDisplayHeightCm` in `device/src/display/grating.h`.
export const DISPLAY_SIZE_CM = { width: 52.7, height: 29.6 };
export const DISPLAY_WIDTH_PX = 1920;

export const DEFAULT_DISPLAY_SETTINGS: DisplaySettings = {
  left: { eye_distance_cm: 25, radius_deg: 20 },
  right: { eye_distance_cm: 25, radius_deg: 20 },
  brightness_percent: 50,
  border_width_deg: 0,
  border_color: "black",
};

type NumericSetting = "eye_distance_cm" | "radius_deg" | "brightness_percent" | "border_width_deg";

export const DISPLAY_SETTING_RANGES: Record<NumericSetting, { label: string; unit: string; min: number; max: number }> = {
  eye_distance_cm: { label: "Eye-to-Screen Distance", unit: "cm", min: 5, max: 60 },
  radius_deg: { label: "Stimulus Radius", unit: "°", min: 0.5, max: 32 },
  brightness_percent: { label: "Brightness", unit: "%", min: 0, max: 100 },
  border_width_deg: { label: "Border Width", unit: "°", min: 0, max: 5 },
};

const toDegrees = (radians: number) => radians * 180 / Math.PI;
const toRadians = (degrees: number) => degrees * Math.PI / 180;
const cmPerPx = DISPLAY_SIZE_CM.width / DISPLAY_WIDTH_PX;

// The largest radius that fits on the display with its border, limited by the display's height
export const maxRadiusDeg = (eyeDistanceCm: number, borderWidthDeg: number) =>
  toDegrees(Math.atan(DISPLAY_SIZE_CM.height / 2 / eyeDistanceCm)) - borderWidthDeg;

// Sizes on one display, at its center
export const displayReadouts = (display: DisplaySettings["left"], borderWidthDeg: number) => {
  const diameterCm = 2 * display.eye_distance_cm * Math.tan(toRadians(display.radius_deg));
  return {
    pxPerDeg: display.eye_distance_cm * toRadians(1) / cmPerPx,
    diameterCm,
    diameterPx: diameterCm / cmPerPx,
    maxRadiusDeg: maxRadiusDeg(display.eye_distance_cm, borderWidthDeg),
  };
};

// The largest change from the background a grating at contrast 1 can make, as a percentage of the output range
export const maxSwingPercent = (brightnessPercent: number) => Math.min(brightnessPercent, 100 - brightnessPercent);

// One message per invalid value, naming the field and its limit
export const displaySettingsErrors = (settings: DisplaySettings): string[] => {
  const errors: string[] = [];
  const checkRange = (key: NumericSetting, value: number, prefix: string) => {
    const { label, unit, min, max } = DISPLAY_SETTING_RANGES[key];
    // An empty input, `NaN`, fails this comparison
    if (!(value >= min && value <= max)) errors.push(`${prefix}${label} must be ${min} to ${max} ${unit}`);
  };

  checkRange("brightness_percent", settings.brightness_percent, "");
  checkRange("border_width_deg", settings.border_width_deg, "");
  for (const [side, display] of [["Left", settings.left], ["Right", settings.right]] as const) {
    const prefix = `${side} display: `;
    checkRange("eye_distance_cm", display.eye_distance_cm, prefix);
    checkRange("radius_deg", display.radius_deg, prefix);

    const maximum = maxRadiusDeg(display.eye_distance_cm, settings.border_width_deg);
    if (display.radius_deg > maximum) {
      errors.push(`${prefix}Radius ${display.radius_deg}° exceeds max ${maximum.toFixed(1)}° at ${display.eye_distance_cm} cm`);
    }
  }
  return errors;
};
