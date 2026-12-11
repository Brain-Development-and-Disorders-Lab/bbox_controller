#pragma once

#include <array>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "display/display_manager.h"
#include "hardware/gpio.h"
#include "timing.h"

// Runs the hardware tests requested from the dashboard. Tests are defined in `kTests` in `test_runner.cpp`:
// - Output tests switch outputs on for the requested duration and pass when it ends
// - The display test shows a vertical grating drifting forward on the left display and a horizontal grating drifting
//   up on the right display for the requested duration, and passes when it ends
// - Input tests pass once each of their inputs has been activated, or fail after 10 s
class TestRunner {
public:
    using Reporter = std::function<void(const std::string& test, const std::string& state)>;

    /// @param reporter Called with each change of a test's state, "running", "passed", or "failed"
    TestRunner(Gpio& gpio, DisplayManager& displays, Reporter reporter);

    /// True if `command` names a hardware test, one of `TEST_COMMANDS` in `shared/commands.json`
    static bool isTest(const std::string& command);
    /// True if the hardware test runs for a duration: every test except the input tests
    static bool hasDuration(const std::string& command);

    /// Starts a hardware test, restarting it if it is already running. An output or display test with a duration
    /// outside 1 ms to `kMaxPulse` fails without switching anything on.
    /// @param test A name for which `isTest()` is true, e.g. "test_water_delivery"
    /// @param durationMs How long an output or display test lasts, ignored by input tests
    /// @param displaySettings Used by the display test only
    void start(const std::string& test, int durationMs, const DisplaySettings& displaySettings);
    /// Reports a test as failed without running it
    void reject(const std::string& test, const std::string& reason);
    /// Stops every running test, reporting each as failed
    void cancelAll();

    /// Finishes tests that have passed or timed out. Call once per frame, after `Gpio::poll()`.
    void update();

    // What a test checks
    enum class Kind { Outputs, Display, Inputs };

    struct Definition {
        const char* name;
        Kind kind;
        std::vector<Output> outputs;  // Outputs tests only
        std::vector<Input> inputs;    // Inputs tests only, each must be activated at some point, not necessarily together
    };

private:
    struct ActiveTest {
        const Definition* definition;
        Clock::time_point deadline;
        std::array<bool, kInputCount> activated{};  // Inputs tests only
    };

    /// Switches off whatever the test switched on
    void stop(const Definition& definition);
    /// Stops the test and reports the result
    void finish(const std::string& test, bool passed);

    Gpio& gpio_;
    DisplayManager& displays_;
    Reporter reporter_;
    std::map<std::string, ActiveTest> active_;
};
