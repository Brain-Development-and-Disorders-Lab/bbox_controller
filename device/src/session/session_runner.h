#pragma once

#include <exception>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "display/display_manager.h"
#include "hardware/gpio.h"
#include "session/protocol.h"
#include "session/session_data.h"
#include "session/session_writer.h"
#include "session/trial.h"
#include "session/trial_context.h"

// Runs a session of a task protocol from the main loop, alternating a training trial of the protocol's stage with an
// interval trial until the session duration has passed. Every trial is recorded with `SessionWriter` and sent as a
// `trial_record` message.
class SessionRunner {
public:
    // Sends `session_state`, `trial_record`, and `input_event` messages to the dashboard
    using Reporter = std::function<void(const nlohmann::json& message)>;

    /// @param dataRoot Where sessions are recorded, see `Storage`
    /// @param seed Seeds the trials' random choices, e.g. the stimulus side. Random by default, tests set it to repeat
    /// the same choices.
    SessionRunner(Gpio& gpio, DisplayManager& displays, std::filesystem::path dataRoot, Reporter reporter,
                  uint32_t seed = std::random_device{}());

    /// Starts the display stimuli, recording, and the first trial, stopping any running session first
    /// @param subject Not blank, checked when the `session_start` message is read
    /// @param dashboard The dashboard that started the session, recorded with the device's own version and commit
    /// @return False if the displays can't be prepared, the session can't be recorded, or the first trial throws
    bool start(Protocol protocol, std::string subject, const DisplaySettings& displaySettings,
               const SoftwareBuild& dashboard);
    /// Ends the session early, recording the interrupted trial. Input changes accepted by `Gpio::poll()` in the frame the
    /// session stops, and stimuli presented in that frame, are not recorded.
    void stop();

    /// Advances the active trial, call once per frame
    void update();

    /// Sends the current `session_state`, e.g. to a newly connected dashboard
    void publishState() const;
    /// Sends a `trial_record` for every trial of the current or last session. Used when a dashboard connects. All
    /// connected dashboards receive the messages.
    void publishTrialRecords() const;

    bool running() const { return state_ == SessionState::Running; }

    /// Folder of the session being recorded relative to the data root, empty when not recording
    std::string activeSessionPath() const { return writer_.active() ? writer_.sessionPath() : ""; }

private:
    /// Creates and begins a trial of `trialType_`. A training trial is corrected for bias from the lever presses
    /// counted since the last training trial started, and the count restarts.
    void startTrial();
    /// Records the active trial, then sends its `trial_record` message and keeps it for `publishTrialRecords()`
    /// @return False if it could not be written to the session files
    bool finishTrial();
    /// Records the active trial as interrupted and stops the session. Used when a trial throws.
    void stopOnError(const std::exception& error);
    /// Closes the recording and reports the final state
    /// @param state `Completed` or `Stopped`
    void finish(SessionState state);
    /// Since the session started, frozen once it has finished
    int elapsedMs() const;

    DisplayManager& displays_;
    std::filesystem::path dataRoot_;
    Reporter reporter_;
    Statistics statistics_;
    TrialContext context_;
    SessionWriter writer_;

    std::optional<Protocol> protocol_;
    std::string subject_;
    SessionState state_ = SessionState::Idle;
    Clock::time_point startedAt_;
    Milliseconds finalElapsed_{0};

    TrialType trialType_ = TrialType::Training;
    int trialNum_ = 0;
    std::unique_ptr<Trial> trial_;
    // Lever presses recorded since the last training trial started, including its interval, for bias correction
    int leftPresses_ = 0;
    int rightPresses_ = 0;
    // The `trial_record` messages of the current or last session, cleared when a session starts
    std::vector<nlohmann::json> trialRecords_;
};
