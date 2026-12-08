#include "diagnostics/test_runner.h"

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

#include <spdlog/spdlog.h>

namespace {
    constexpr std::chrono::seconds kInputTestTimeout{10};

    // Matches `TEST_COMMANDS` in `shared/commands.json`
    constexpr std::array<const char*, 6> kTests = {"test_water_delivery", "test_led_levers", "test_led_port",
                                                   "test_displays",       "test_input_levers", "test_input_ir"};
}

bool TestRunner::isTest(const std::string& command) {
    return std::find(kTests.begin(), kTests.end(), command) != kTests.end();
}

TestRunner::TestRunner(Gpio& gpio, DisplayManager& displays, Reporter reporter)
    : gpio_(gpio), displays_(displays), reporter_(std::move(reporter)) {}

void TestRunner::start(const std::string& test, int durationMs) {
    // Restarting a test cancels the previous run
    if (auto it = active_.find(test); it != active_.end()) {
        if (it->second.cleanup) {
            it->second.cleanup();
        }
        active_.erase(it);
    }

    // Bounded so a mistyped duration cannot hold the water valve open
    const bool inputTest = test == "test_input_levers" || test == "test_input_ir";
    if (!inputTest && (durationMs < 1 || Milliseconds(durationMs) > kMaxPulse)) {
        reject(test, fmt::format("duration {} ms is outside 1 to {} ms", durationMs, kMaxPulse.count()));
        return;
    }

    // GPIO outputs are pulsed, so they switch off at the end of the duration rather than at the next frame. This
    // matters for the water valve, whose open time sets the volume delivered.
    const auto duration = std::chrono::milliseconds(durationMs);
    if (test == "test_water_delivery") {
        startOutputTest(test, durationMs, [this, duration]() { gpio_.pulse(Output::WaterValve, duration); },
                        [this]() { gpio_.write(Output::WaterValve, false); });
    } else if (test == "test_led_levers") {
        startOutputTest(
            test, durationMs,
            [this, duration]() {
                gpio_.pulse(Output::LeftLeverLight, duration);
                gpio_.pulse(Output::RightLeverLight, duration);
            },
            [this]() {
                gpio_.write(Output::LeftLeverLight, false);
                gpio_.write(Output::RightLeverLight, false);
            });
    } else if (test == "test_led_port") {
        startOutputTest(test, durationMs, [this, duration]() { gpio_.pulse(Output::NoseLight, duration); },
                        [this]() { gpio_.write(Output::NoseLight, false); });
    } else if (test == "test_displays") {
        startOutputTest(test, durationMs, [this]() { displays_.setTestPattern(true); },
                        [this]() { displays_.setTestPattern(false); });
    } else if (test == "test_input_levers") {
        // Both levers need to be pressed at some point, not necessarily together
        startInputTest(test, [this, left = false, right = false]() mutable {
            left = left || gpio_.read(Input::LeftLever);
            right = right || gpio_.read(Input::RightLever);
            return left && right;
        });
    } else if (test == "test_input_ir") {
        startInputTest(test, [this]() { return gpio_.read(Input::NosePoke); });
    } else {
        return;
    }

    spdlog::info("[Test] Started {}", test);
    reporter_(test, "running");
}

void TestRunner::reject(const std::string& test, const std::string& reason) {
    spdlog::warn("[Test] {} not run: {}", test, reason);
    reporter_(test, "failed");
}

void TestRunner::cancelAll() {
    while (!active_.empty()) {
        // A copy, since `finish()` erases the entry holding the name
        const std::string test = active_.begin()->first;
        finish(test, false);
    }
}

void TestRunner::update() {
    const auto now = Clock::now();

    // Collect first, since finishing a test modifies `active_`
    std::vector<std::pair<std::string, bool>> finished;
    for (auto& [test, active] : active_) {
        if (active.passed && active.passed()) {
            finished.emplace_back(test, true);
        } else if (now >= active.deadline) {
            // Output tests pass once their duration is up, input tests fail if not triggered
            finished.emplace_back(test, !active.passed);
        }
    }

    for (const auto& [test, passed] : finished) {
        finish(test, passed);
    }
}

void TestRunner::startOutputTest(const std::string& test, int durationMs, const std::function<void()>& start,
                                 std::function<void()> stop) {
    start();
    active_[test] = {Clock::now() + std::chrono::milliseconds(durationMs), nullptr, std::move(stop)};
}

void TestRunner::startInputTest(const std::string& test, std::function<bool()> passed) {
    active_[test] = {Clock::now() + kInputTestTimeout, std::move(passed), nullptr};
}

void TestRunner::finish(const std::string& test, bool passed) {
    auto it = active_.find(test);
    if (it->second.cleanup) {
        it->second.cleanup();
    }
    active_.erase(it);

    if (passed) {
        spdlog::info("[Test] {} passed", test);
    } else {
        spdlog::warn("[Test] {} failed", test);
    }
    reporter_(test, passed ? "passed" : "failed");
}
