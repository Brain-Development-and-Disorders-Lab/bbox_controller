#include "display/grating.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

#include <spdlog/fmt/fmt.h>

namespace {
    constexpr double kPi = 3.14159265358979323846;

    double radians(double degrees) {
        return degrees * kPi / 180.0;
    }

    /// @throws std::invalid_argument if `value` is outside `minimum` to `maximum`
    void checkRange(const std::string& name, double value, double minimum, double maximum) {
        // NaN fails this comparison
        if (!(value >= minimum && value <= maximum)) {
            throw std::invalid_argument(fmt::format("{} {} is outside {} to {}", name, value, minimum, maximum));
        }
    }

    /// 1 for zero and positive values, -1 for negative values
    double sign(double value) {
        return value >= 0.0 ? 1.0 : -1.0;
    }
}

void validate(const Grating& grating) {
    checkRange("spatial_frequency_cpd", grating.spatial_frequency_cpd, 0.0, 0.8);
    checkRange("temporal_frequency_hz", grating.temporal_frequency_hz, 0.0, 15.0);
    checkRange("contrast", grating.contrast, 0.0, 1.0);
    if (!std::isfinite(grating.phase_deg)) {
        throw std::invalid_argument("phase_deg must be finite");
    }

    const bool horizontalDirection = grating.direction == Direction::Up || grating.direction == Direction::Down;
    if (horizontalDirection != (grating.orientation == Orientation::Horizontal)) {
        throw std::invalid_argument(fmt::format("direction \"{}\" does not apply to a {} grating",
                                                nlohmann::json(grating.direction).get<std::string>(),
                                                nlohmann::json(grating.orientation).get<std::string>()));
    }
}

DisplaySettings parseDisplaySettings(const nlohmann::json& data) {
    const DisplaySettings settings = data.get<DisplaySettings>();
    // An unknown name converts to the first enum value. The name is compared with the value converted back.
    if (nlohmann::json(settings.border_color) != data.at("border_color")) {
        throw std::invalid_argument("border_color must be \"black\" or \"white\"");
    }

    checkRange("brightness_percent", settings.brightness_percent, 0.0, 100.0);
    checkRange("border_width_deg", settings.border_width_deg, 0.0, 5.0);
    for (const auto& [name, display] : {std::pair{"left", settings.left}, std::pair{"right", settings.right}}) {
        const std::string context = std::string(name) + " display: ";
        checkRange(context + "eye_distance_cm", display.eye_distance_cm, 5.0, 60.0);
        checkRange(context + "radius_deg", display.radius_deg, 0.5, 32.0);

        const double maximum = maxRadiusDeg(display.eye_distance_cm, settings.border_width_deg);
        if (display.radius_deg > maximum) {
            throw std::invalid_argument(fmt::format("{}radius_deg {} exceeds the maximum {:.1f} at {} cm", context,
                                                    display.radius_deg, maximum, display.eye_distance_cm));
        }
    }
    return settings;
}

double maxRadiusDeg(double eyeDistanceCm, double borderWidthDeg) {
    return std::atan(kDisplayHeightCm / 2.0 / eyeDistanceCm) * 180.0 / kPi - borderWidthDeg;
}

PatchGeometry patchGeometry(const DisplaySettings::Display& display, double borderWidthDeg, double cmPerPx) {
    PatchGeometry geometry;
    geometry.px_per_deg = display.eye_distance_cm * radians(1.0) / cmPerPx;
    geometry.radius_px = static_cast<int>(
        std::lround(display.eye_distance_cm * std::tan(radians(display.radius_deg)) / cmPerPx));
    geometry.border_px = static_cast<int>(std::lround(borderWidthDeg * geometry.px_per_deg));
    return geometry;
}

uint8_t backgroundLevel(double brightnessPercent) {
    return static_cast<uint8_t>(std::lround(brightnessPercent / 100.0 * 255.0));
}

void gratingLevels(const Grating& grating, double brightnessPercent, double pxPerDeg, bool forwardIsRight,
                   uint64_t frame, double refreshHz, std::vector<uint8_t>& levels) {
    // Mean level G and amplitude A, as output values from 0 to 1
    const double mean = brightnessPercent / 100.0;
    const double amplitude = grating.contrast * std::min(mean, 1.0 - mean);

    const double k = 2.0 * kPi * grating.spatial_frequency_cpd / pxPerDeg;
    const double temporalPhase = std::fmod(2.0 * kPi * grating.temporal_frequency_hz * frame / refreshHz, 2.0 * kPi);
    const double phase = radians(grating.phase_deg);

    // +u is the direction of motion. Display y increases downward.
    double direction = 1.0;
    switch (grating.direction) {
        case Direction::Forward:
            direction = forwardIsRight ? 1.0 : -1.0;
            break;
        case Direction::Backward:
            direction = forwardIsRight ? -1.0 : 1.0;
            break;
        case Direction::Up:
            direction = -1.0;
            break;
        case Direction::Down:
            break;
    }

    const double center = levels.size() / 2.0;
    for (size_t i = 0; i < levels.size(); i++) {
        const double u = direction * (i + 0.5 - center);
        double s = 0.0;
        if (grating.motion == Motion::Drift) {
            s = std::sin(k * u - temporalPhase + phase);
            s = grating.wave == Wave::Square ? sign(s) : s;
        } else {
            s = std::sin(k * u + phase);
            s = (grating.wave == Wave::Square ? sign(s) : s) * std::sin(temporalPhase);
        }
        levels[i] = static_cast<uint8_t>(std::lround((mean + amplitude * s) * 255.0));
    }
}
