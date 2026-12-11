#pragma once

#include <cstdint>
#include <filesystem>
#include <random>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "display/display_manager.h"
#include "hardware/gpio.h"
#include "session/session_runner.h"
#include "support/fake_gpio.h"
#include "support/files.h"
#include "support/manual_time.h"

// A behavior box for session tests: fake GPIO, no open display, a temporary data root, and stopped time. Time moves
// only in `run()`, in frames 1 ms apart. Each frame polls the inputs and updates the session, like the main loop.
//
// Times in the messages are exact: a test asserts them as literals, e.g. `0.110` for 110 ms after the session start.
class SessionHarness {
public:
    // The first training trial's stimulus is on the right. The first output of `std::mt19937` with this seed is even.
    static constexpr uint32_t kSeed = std::mt19937::default_seed;

    SessionHarness();

    /// Starts a session of `stage` now
    void start(const Stage& stage, int sessionDurationMin = 60);
    /// Runs frames until `duration` has passed
    void run(Milliseconds duration);
    /// An input edge now. The change is accepted `kInputDebounce` later and recorded at this time.
    void press(Input input) { hardware_.edge(input, true); }
    void release(Input input) { hardware_.edge(input, false); }

    /// The messages of `type` sent to the dashboard, oldest first, e.g. "session_state"
    std::vector<nlohmann::json> messages(const std::string& type) const;
    /// The `trial` row of each `trial_record` message, the trials table's columns
    std::vector<nlohmann::json> trials() const;
    /// The folder of the last session started
    std::filesystem::path sessionFolder() const;

private:
    /// Waits for the pulse thread to close the water valve if its deadline has passed. Each frame then sees the same
    /// outputs.
    void waitForValve() const;

    // In construction order: `gpio` uses `hardware_`, the session uses every other member
    ManualTime time_;
    TempDir dataRoot_;
    FakeHardware hardware_;
    std::vector<nlohmann::json> messages_;
    Stage stage_;

public:
    Gpio gpio;
    DisplayManager displays;
    SessionRunner session;
};
