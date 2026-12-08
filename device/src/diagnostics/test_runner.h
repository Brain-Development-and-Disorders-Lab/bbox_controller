#pragma once

#include <chrono>
#include <functional>
#include <map>
#include <string>

#include "display/display_manager.h"
#include "hardware/gpio.h"
#include "timing.h"

// Runs the hardware tests requested from the dashboard
class TestRunner {
public:
    using Reporter = std::function<void(const std::string& test, const std::string& state)>;

    /// @param reporter Called with each change of a test's state, "running", "passed", or "failed"
    TestRunner(Gpio& gpio, DisplayManager& displays, Reporter reporter);

    /// True if `command` names a hardware test, one of `TEST_COMMANDS` in `shared/commands.json`
    static bool isTest(const std::string& command);

    /// Starts a hardware test, restarting it if it is already running. An output test with a duration outside 1 ms
    /// to `kMaxPulse` fails without switching anything on.
    /// @param test A name for which `isTest()` is true, e.g. "test_water_delivery"
    /// @param durationMs How long an output test stays on, input tests wait up to 10 s regardless
    void start(const std::string& test, int durationMs);
    /// Reports a test as failed without running it
    void reject(const std::string& test, const std::string& reason);
    /// Stops every running test, reporting each as failed
    void cancelAll();

    /// Finishes tests that have passed or timed out, call once per frame
    void update();

private:
    struct ActiveTest {
        Clock::time_point deadline;
        std::function<bool()> passed;   // Input tests only, checked every frame
        std::function<void()> cleanup;  // Output tests only, switches the hardware back off
    };

    /// Switches an output on, passing once `durationMs` is up
    /// @param start Switches the output under test on
    /// @param stop Switches it off, when the test finishes or is restarted
    void startOutputTest(const std::string& test, int durationMs, const std::function<void()>& start,
                         std::function<void()> stop);
    /// Waits for an input, failing if it isn't triggered before the timeout
    /// @param passed Checked every frame, true once the input has been triggered
    void startInputTest(const std::string& test, std::function<bool()> passed);
    /// Switches off any output under test and reports the result
    void finish(const std::string& test, bool passed);

    Gpio& gpio_;
    DisplayManager& displays_;
    Reporter reporter_;
    std::map<std::string, ActiveTest> active_;
};
