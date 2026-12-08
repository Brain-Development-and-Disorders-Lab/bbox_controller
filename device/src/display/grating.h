#pragma once

#include <cstdint>
#include <vector>

#include <nlohmann/json.hpp>

// Sinusoidal and square-wave grating stimuli, shown in a circular patch centered on each display. Sizes are in degrees
// of visual angle at the subject's eye. This file has no SDL dependency. `DisplayManager` draws the gratings.

// Active area of each display, placeholder values. Mirrored by `DISPLAY_SIZE_CM` in `dashboard/src/lib/display.ts`.
inline constexpr double kDisplayWidthCm = 52.7;
inline constexpr double kDisplayHeightCm = 29.6;

// Bar orientation. Vertical bars vary along the display's x axis, horizontal bars along its y axis.
enum class Orientation { Vertical, Horizontal };
// Forward and backward apply to vertical gratings, forward is toward the subject's nose. Up and down apply to
// horizontal gratings.
enum class Direction { Forward, Backward, Up, Down };
enum class Motion { Drift, Counterphase };
enum class Wave { Sine, Square };
enum class BorderColor { Black, White };

NLOHMANN_JSON_SERIALIZE_ENUM(Orientation, {{Orientation::Vertical, "vertical"}, {Orientation::Horizontal, "horizontal"}})
NLOHMANN_JSON_SERIALIZE_ENUM(Direction, {{Direction::Forward, "forward"},
                                         {Direction::Backward, "backward"},
                                         {Direction::Up, "up"},
                                         {Direction::Down, "down"}})
NLOHMANN_JSON_SERIALIZE_ENUM(Motion, {{Motion::Drift, "drift"}, {Motion::Counterphase, "counterphase"}})
NLOHMANN_JSON_SERIALIZE_ENUM(Wave, {{Wave::Sine, "sine"}, {Wave::Square, "square"}})
NLOHMANN_JSON_SERIALIZE_ENUM(BorderColor, {{BorderColor::Black, "black"}, {BorderColor::White, "white"}})

// One grating. The direction sets which way the phase advances along the carrier axis, for drifting and counterphase
// gratings alike.
struct Grating {
    Motion motion = Motion::Drift;
    Orientation orientation = Orientation::Vertical;
    Direction direction = Direction::Forward;
    double spatial_frequency_cpd = 0.04;  // 0 to 0.8 cycles per degree, 0 flickers the whole patch
    double temporal_frequency_hz = 2.0;   // 0 to 15 Hz
    double contrast = 1.0;                // 0 to 1
    double phase_deg = 0.0;
    Wave wave = Wave::Sine;
};

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Grating, motion, orientation, direction, spatial_frequency_cpd,
                                   temporal_frequency_hz, contrast, phase_deg, wave)

/// Checks the ranges above, and that the direction applies to the orientation
/// @throws std::invalid_argument naming the first invalid value
void validate(const Grating& grating);

// Grating settings fixed for a session, sent by the dashboard with `session_start` and `test_displays`
struct DisplaySettings {
    // Settings of one display
    struct Display {
        double eye_distance_cm = 25.0;  // 5 to 60, from the eye perpendicular to the display's center
        double radius_deg = 20.0;       // 0.5 to 32, and the patch and border must fit on the display
    };

    Display left;
    Display right;
    double brightness_percent = 50.0;  // 0 to 100, the background and mean grating level
    double border_width_deg = 0.0;     // 0 to 5, drawn outside the patch, 0 for no border
    BorderColor border_color = BorderColor::Black;
};

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(DisplaySettings::Display, eye_distance_cm, radius_deg)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(DisplaySettings, left, right, brightness_percent, border_width_deg, border_color)

/// Reads display settings and checks every range, and that each patch and its border fit on the display
/// @throws nlohmann::json::exception if a field is missing or mistyped, std::invalid_argument if a value is invalid
DisplaySettings parseDisplaySettings(const nlohmann::json& data);

/// The largest patch radius that fits on the display with its border, limited by the display's height
double maxRadiusDeg(double eyeDistanceCm, double borderWidthDeg);

// A display's patch size in pixels, recorded with the session
struct PatchGeometry {
    double px_per_deg = 0.0;  // At the display's center
    int radius_px = 0;
    int border_px = 0;
};

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(PatchGeometry, px_per_deg, radius_px, border_px)

/// Patch size for a display, the circle's edge subtends `radius_deg` from the eye
/// @param cmPerPx Width of one pixel on the display
PatchGeometry patchGeometry(const DisplaySettings::Display& display, double borderWidthDeg, double cmPerPx);

/// The background output level, 0 to 255
uint8_t backgroundLevel(double brightnessPercent);

/// Output levels along a grating's carrier axis for one frame, 0 to 255
/// @param levels Filled in place. Level `i` is for the pixel centered `i + 0.5 - levels.size() / 2` pixels from the
/// display's center, along x for vertical gratings and y (downward) for horizontal gratings.
/// @param forwardIsRight True for the left display, whose right edge is toward the subject's nose
/// @param frame Frames since the grating's onset, 0 for the first frame showing it
void gratingLevels(const Grating& grating, double brightnessPercent, double pxPerDeg, bool forwardIsRight,
                   uint64_t frame, double refreshHz, std::vector<uint8_t>& levels);
