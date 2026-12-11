// Grating stimuli: levels, drift direction, patch size, and validation

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

#include <doctest/doctest.h>

#include "display/grating.h"

namespace {
    // 10 px per degree at 0.1 cycles per degree: one 100 px cycle across the levels
    constexpr double kPxPerDeg = 10.0;
    constexpr double kRefreshHz = 60.0;
    constexpr size_t kPixels = 100;
    constexpr double kPi = 3.14159265358979323846;

    Grating sine(double contrast = 1.0) {
        Grating grating;
        grating.spatial_frequency_cpd = 0.1;
        grating.contrast = contrast;
        return grating;
    }

    std::vector<uint8_t> levels(const Grating& grating, double brightness, bool forwardIsRight, uint64_t frame) {
        std::vector<uint8_t> result(kPixels);
        gratingLevels(grating, brightness, kPxPerDeg, forwardIsRight, frame, kRefreshHz, result);
        return result;
    }

    /// True if `after` is `before` moved toward higher indices by `pixels`, within one level of rounding
    bool movedBy(const std::vector<uint8_t>& before, const std::vector<uint8_t>& after, int pixels) {
        for (int i = 0; i < static_cast<int>(after.size()); i++) {
            const int source = i - pixels;
            if (source >= 0 && source < static_cast<int>(before.size()) && std::abs(after[i] - before[source]) > 1) {
                return false;
            }
        }
        return true;
    }
}

TEST_CASE("A grating varies around the background level by its contrast") {
    // At 80 % brightness the amplitude is limited by the headroom to white: 0.8 +/- 0.2
    const std::vector<uint8_t> full = levels(sine(1.0), 80.0, true, 0);
    CHECK(*std::min_element(full.begin(), full.end()) == 153);
    CHECK(*std::max_element(full.begin(), full.end()) == 255);

    const std::vector<uint8_t> blank = levels(sine(0.0), 80.0, true, 0);
    CHECK(std::all_of(blank.begin(), blank.end(), [](uint8_t level) { return level == backgroundLevel(80.0); }));
}

TEST_CASE("Forward drift moves toward the subject's nose on each display") {
    // 6 Hz at 60 Hz is 0.1 cycles, 10 px, per frame
    Grating grating = sine();
    grating.temporal_frequency_hz = 6.0;

    SUBCASE("Left display: toward its right edge") {
        CHECK(movedBy(levels(grating, 50.0, true, 0), levels(grating, 50.0, true, 1), 10));
        CHECK_FALSE(movedBy(levels(grating, 50.0, true, 0), levels(grating, 50.0, true, 1), -10));
    }
    SUBCASE("Right display: toward its left edge") {
        CHECK(movedBy(levels(grating, 50.0, false, 0), levels(grating, 50.0, false, 1), -10));
        CHECK_FALSE(movedBy(levels(grating, 50.0, false, 0), levels(grating, 50.0, false, 1), 10));
    }
    SUBCASE("Horizontal bars drifting up: toward the top of the display") {
        grating.orientation = Orientation::Horizontal;
        grating.direction = Direction::Up;
        CHECK(movedBy(levels(grating, 50.0, true, 0), levels(grating, 50.0, true, 1), -10));
        CHECK_FALSE(movedBy(levels(grating, 50.0, true, 0), levels(grating, 50.0, true, 1), 10));
    }
}

TEST_CASE("The patch's edge subtends radius_deg at the eye") {
    // 45 degrees at 20 cm is 20 cm from the center, 200 px at 0.1 cm per pixel
    const PatchGeometry geometry = patchGeometry({20.0, 45.0}, 1.0, 0.1);
    CHECK(geometry.radius_px == 200);
    CHECK(geometry.px_per_deg == doctest::Approx(20.0 * kPi / 180.0 / 0.1));
    CHECK(geometry.border_px == 3);
}

TEST_CASE("Invalid gratings and display settings are rejected") {
    CHECK_NOTHROW(validate(Grating{}));
    Grating grating;
    grating.direction = Direction::Up;
    CHECK_THROWS(validate(grating));
    grating = Grating{};
    grating.contrast = 1.5;
    CHECK_THROWS(validate(grating));
    grating = Grating{};
    grating.phase_deg = NAN;
    CHECK_THROWS(validate(grating));

    CHECK_NOTHROW(parseDisplaySettings(DisplaySettings{}));
    nlohmann::json settings = DisplaySettings{};
    settings["border_color"] = "red";
    CHECK_THROWS(parseDisplaySettings(settings));
    // The display's height fits about 30.6 degrees at 25 cm
    settings = DisplaySettings{};
    settings["right"]["radius_deg"] = 31.0;
    CHECK_THROWS(parseDisplaySettings(settings));
}
