#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include "display/grating.h"

namespace {
    constexpr double kPi = 3.14159265358979323846;
    // A display of width `kDisplayWidthCm`, 1920 px wide
    constexpr double kCmPerPx = kDisplayWidthCm / 1920.0;

    // 20 px per degree at 0.05 cycles per degree is a 400 px period. At 15 Hz and 60 Hz refresh the phase advances a
    // quarter cycle, 100 px, each frame.
    constexpr double kPxPerDeg = 20.0;
    constexpr int kQuarterPeriod = 100;

    Grating quarterStepGrating() {
        Grating grating;
        grating.spatial_frequency_cpd = 0.05;
        grating.temporal_frequency_hz = 15.0;
        return grating;
    }

    std::vector<uint8_t> levels(const Grating& grating, uint64_t frame, bool forwardIsRight = true,
                                double brightnessPercent = 50.0) {
        std::vector<uint8_t> result(800);
        gratingLevels(grating, brightnessPercent, kPxPerDeg, forwardIsRight, frame, 60.0, result);
        return result;
    }

    /// True if `after` is `before` moved by `shift` pixels, over the pixels both contain
    bool shifted(const std::vector<uint8_t>& before, const std::vector<uint8_t>& after, int shift) {
        for (int i = std::max(0, -shift); i < static_cast<int>(before.size()) - std::max(0, shift); i++) {
            if (after[i + shift] != before[i]) {
                return false;
            }
        }
        return true;
    }

    std::string parseError(const nlohmann::json& data) {
        try {
            parseDisplaySettings(data);
        } catch (const std::invalid_argument& error) {
            return error.what();
        }
        return "";
    }
}

TEST_CASE("patchGeometry scales degrees to pixels") {
    SUBCASE("Worked example") {
        const PatchGeometry geometry = patchGeometry({25.0, 20.0}, 0.5, kCmPerPx);
        CHECK(geometry.px_per_deg == doctest::Approx(15.90).epsilon(0.001));
        CHECK(geometry.px_per_deg / 0.04 == doctest::Approx(397.5).epsilon(0.001));
        CHECK(geometry.radius_px == 332);
        CHECK(geometry.border_px == 8);
        CHECK(maxRadiusDeg(25.0, 0.0) == doctest::Approx(30.63).epsilon(0.001));
    }

    SUBCASE("Radius subtends radius_deg from the eye") {
        for (const double distance : {10.0, 25.0, 40.0}) {
            for (const double radius : {5.0, 20.0, 30.0}) {
                CAPTURE(distance);
                CAPTURE(radius);
                const double expected = distance * std::tan(radius * kPi / 180.0) / kCmPerPx;
                CHECK(std::abs(patchGeometry({distance, radius}, 0.0, kCmPerPx).radius_px - expected) <= 0.5);
            }
        }
    }
}

TEST_CASE("backgroundLevel is the brightness as an output level") {
    CHECK(backgroundLevel(0.0) == 0);
    CHECK(backgroundLevel(50.0) == 128);
    CHECK(backgroundLevel(100.0) == 255);
}

TEST_CASE("gratingLevels") {
    SUBCASE("Swings around the background by contrast times the available amplitude") {
        const auto full = levels(quarterStepGrating(), 0);
        CHECK(*std::min_element(full.begin(), full.end()) == 0);
        CHECK(*std::max_element(full.begin(), full.end()) == 255);

        // At 80% brightness the amplitude is 0.2
        const auto bright = levels(quarterStepGrating(), 0, true, 80.0);
        CHECK(*std::min_element(bright.begin(), bright.end()) == 153);
        CHECK(*std::max_element(bright.begin(), bright.end()) == 255);

        Grating none = quarterStepGrating();
        none.contrast = 0.0;
        const auto flat = levels(none, 0);
        CHECK(std::all_of(flat.begin(), flat.end(), [](uint8_t level) { return level == backgroundLevel(50.0); }));
    }

    SUBCASE("Matches the sine at the pixel's center") {
        Grating grating = quarterStepGrating();
        grating.phase_deg = 30.0;
        const auto result = levels(grating, 3);
        for (const size_t i : {0, 123, 400, 799}) {
            const double u = i + 0.5 - 400.0;
            const double s = std::sin(2.0 * kPi * u / 400.0 - 3.0 * kPi / 2.0 + kPi / 6.0);
            CHECK(result[i] == std::lround((0.5 + 0.5 * s) * 255.0));
        }
    }

    SUBCASE("Forward drifts toward the nose on both displays") {
        const Grating grating = quarterStepGrating();
        // The left display's nose side is +x, the right display's is -x
        CHECK(shifted(levels(grating, 0, true), levels(grating, 1, true), kQuarterPeriod));
        CHECK(shifted(levels(grating, 0, false), levels(grating, 1, false), -kQuarterPeriod));

        Grating backward = grating;
        backward.direction = Direction::Backward;
        CHECK(shifted(levels(backward, 0, true), levels(backward, 1, true), -kQuarterPeriod));
    }

    SUBCASE("Up drifts toward the top of the display") {
        Grating grating = quarterStepGrating();
        grating.orientation = Orientation::Horizontal;
        grating.direction = Direction::Up;
        CHECK(shifted(levels(grating, 0), levels(grating, 1), -kQuarterPeriod));
        grating.direction = Direction::Down;
        CHECK(shifted(levels(grating, 0), levels(grating, 1), kQuarterPeriod));
    }

    SUBCASE("Zero spatial frequency flickers the whole patch") {
        Grating grating = quarterStepGrating();
        grating.spatial_frequency_cpd = 0.0;
        const auto result = levels(grating, 1);
        CHECK(std::all_of(result.begin(), result.end(), [&](uint8_t level) { return level == result[0]; }));
        CHECK(result[0] != backgroundLevel(50.0));

        // A square wave at a zero crossing is at its high level
        grating.wave = Wave::Square;
        const auto first = levels(grating, 0);
        CHECK(std::all_of(first.begin(), first.end(), [](uint8_t level) { return level == 255; }));
    }

    SUBCASE("Counterphase modulates a stationary pattern") {
        Grating grating = quarterStepGrating();
        grating.motion = Motion::Counterphase;
        grating.wave = Wave::Square;

        const auto start = levels(grating, 0);
        CHECK(std::all_of(start.begin(), start.end(), [](uint8_t level) { return level == backgroundLevel(50.0); }));

        // A quarter cycle later the square wave is at full amplitude, half a cycle later it has reversed
        const auto peak = levels(grating, 1);
        const auto reversed = levels(grating, 3);
        for (size_t i = 0; i < peak.size(); i++) {
            CHECK((peak[i] == 0 || peak[i] == 255));
            CHECK(reversed[i] == 255 - peak[i]);
        }
    }
}

TEST_CASE("validate rejects invalid gratings") {
    CHECK_NOTHROW(validate(Grating{}));

    Grating grating;
    grating.orientation = Orientation::Horizontal;
    CHECK_THROWS_AS(validate(grating), std::invalid_argument);
    grating.direction = Direction::Down;
    CHECK_NOTHROW(validate(grating));

    grating = {};
    grating.spatial_frequency_cpd = 0.81;
    CHECK_THROWS_AS(validate(grating), std::invalid_argument);
    grating = {};
    grating.temporal_frequency_hz = -1.0;
    CHECK_THROWS_AS(validate(grating), std::invalid_argument);
    grating = {};
    grating.contrast = 1.5;
    CHECK_THROWS_AS(validate(grating), std::invalid_argument);
}

TEST_CASE("parseDisplaySettings") {
    const nlohmann::json valid = DisplaySettings{};

    SUBCASE("Reads valid settings") {
        nlohmann::json data = valid;
        data["right"]["eye_distance_cm"] = 30.0;
        data["border_color"] = "white";
        const DisplaySettings settings = parseDisplaySettings(data);
        CHECK(settings.left.eye_distance_cm == 25.0);
        CHECK(settings.right.eye_distance_cm == 30.0);
        CHECK(settings.border_color == BorderColor::White);
    }

    SUBCASE("Rejects out-of-range values") {
        for (const auto& [field, value] : std::vector<std::pair<std::string, double>>{
                 {"/left/eye_distance_cm", 4.9},
                 {"/right/eye_distance_cm", 61.0},
                 {"/left/radius_deg", 0.4},
                 {"/brightness_percent", 101.0},
                 {"/border_width_deg", -0.1},
             }) {
            const std::string pointer = field;
            CAPTURE(pointer);
            nlohmann::json data = valid;
            data[nlohmann::json::json_pointer(pointer)] = value;
            CHECK(parseError(data).find("is outside") != std::string::npos);
        }
    }

    SUBCASE("Rejects an unknown border color") {
        nlohmann::json data = valid;
        data["border_color"] = "gray";
        CHECK(parseError(data) == "border_color must be \"black\" or \"white\"");
    }

    SUBCASE("Rejects a patch and border that do not fit") {
        // At 25 cm the display fits 30.63 degrees, 30.13 with a 0.5 degree border
        nlohmann::json data = valid;
        data["border_width_deg"] = 0.5;
        data["right"]["radius_deg"] = 30.0;
        CHECK(parseError(data).empty());
        data["right"]["radius_deg"] = 30.5;
        CHECK(parseError(data) == "right display: radius_deg 30.5 exceeds the maximum 30.1 at 25 cm");
    }

    SUBCASE("Rejects a missing field") {
        nlohmann::json data = valid;
        data.erase("brightness_percent");
        CHECK_THROWS_AS(parseDisplaySettings(data), nlohmann::json::exception);
    }
}
