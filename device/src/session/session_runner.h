#pragma once

#include <exception>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "display/display_manager.h"
#include "hardware/gpio.h"
#include "session/protocol.h"
#include "session/session_data.h"
#include "session/session_writer.h"
#include "session/timer.h"
#include "session/trial.h"
#include "session/trial_context.h"

// Runs a session of a task protocol from the main loop, stepping through its timeline, running each item `repeat`
// times and starting over at the end if the timeline loops. The session completes at the end of the timeline or when
// the session duration has passed. Every trial is recorded with `SessionWriter` and sent as a `trial_record` message.
class SessionRunner {
public:
    // Sends `session_state`, `trial_record`, and `input_event` messages to the dashboard
    using Reporter = std::function<void(const nlohmann::json& message)>;

    /// @param dataRoot Where sessions are recorded, see `Storage`
    SessionRunner(Gpio& gpio, DisplayManager& displays, std::filesystem::path dataRoot, Reporter reporter);

    /// Starts the display stimuli, recording, and the first trial, stopping any running session first
    /// @return False if the subject is empty, the displays can't be prepared, the session can't be recorded, or the first
    /// trial throws
    bool start(Protocol protocol, std::string subject, const DisplaySettings& displaySettings);
    /// Ends the session early, recording the interrupted trial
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
    /// Creates and begins the trial for the current timeline item and repetition
    void startTrial();
    /// Records the active trial, then sends its `trial_record` message and keeps it for `publishTrialRecords()`
    /// @return False if it could not be written to the session files
    bool finishTrial();
    /// Moves to the next repetition or item, looping or completing at the end of the timeline
    void advance();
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

    size_t itemIndex_ = 0;
    int repetition_ = 0;
    int trialNum_ = 0;
    std::unique_ptr<Trial> trial_;
    // The `trial_record` messages of the current or last session, cleared when a session starts
    std::vector<nlohmann::json> trialRecords_;
};
