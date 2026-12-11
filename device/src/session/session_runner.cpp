#include "session/session_runner.h"

#include <spdlog/spdlog.h>

#include "logging.h"
#include "session/trials/interval_trial.h"
#include "session/trials/stage_trial.h"

SessionRunner::SessionRunner(Gpio& gpio, DisplayManager& displays, std::filesystem::path dataRoot, Reporter reporter,
                             uint32_t seed)
    : displays_(displays),
      dataRoot_(std::move(dataRoot)),
      reporter_(std::move(reporter)),
      context_(gpio, displays, statistics_, reporter_, seed) {}

bool SessionRunner::start(Protocol protocol, std::string subject, const DisplaySettings& displaySettings,
                          const SoftwareBuild& dashboard) {
    if (running()) {
        spdlog::warn("[Session] Stopping \"{}\" to start a new session", protocol_->name);
        stop();
    }

    // The recording includes each display's patch size, set by `startStimuli()`
    if (!displays_.startStimuli(displaySettings)) {
        spdlog::error("[Session] Unable to prepare the displays, the session was not started");
        return false;
    }
    nlohmann::json display = {{"settings", displaySettings}, {"refresh_hz", displays_.refreshHz()}};
    for (const auto& [side, name] : {std::pair{DisplaySide::Left, "left"}, std::pair{DisplaySide::Right, "right"}}) {
        display["geometry"][name] = nullptr;
        if (const auto geometry = displays_.patchGeometry(side)) {
            display["geometry"][name] = *geometry;
        }
    }
    if (!writer_.open(dataRoot_, subject, protocol, display, dashboard)) {
        displays_.stopStimuli();
        return false;
    }

    spdlog::info("[Session] Starting \"{}\" ({} min) for subject {}", protocol.name, protocol.sessionDurationMin,
                 subject);
    protocol_ = std::move(protocol);
    subject_ = std::move(subject);
    statistics_ = {};
    trialRecords_.clear();
    state_ = SessionState::Running;
    startedAt_ = Clock::now();
    trialType_ = TrialType::Training;
    trialNum_ = 0;
    leftPresses_ = 0;
    rightPresses_ = 0;
    try {
        startTrial();
    } catch (const std::exception& error) {
        stopOnError(error);
        return false;
    }
    return true;
}

void SessionRunner::stop() {
    if (!running()) {
        return;
    }
    spdlog::info("[Session] Stopped \"{}\"", protocol_->name);
    // The trial in progress is recorded as interrupted
    finishTrial();
    finish(SessionState::Stopped);
}

void SessionRunner::update() {
    if (!running()) {
        return;
    }

    try {
        const Statistics before = statistics_;
        // This frame's input changes are recorded before the session end check
        context_.sample();

        // The trial in progress is recorded as interrupted. Compared in whole minutes: the session duration in the
        // clock's nanoseconds would overflow for very long sessions.
        const auto elapsed = std::chrono::duration_cast<std::chrono::minutes>(Clock::now() - startedAt_);
        if (elapsed >= std::chrono::minutes(protocol_->sessionDurationMin)) {
            logSuccess("[Session] Completed \"{}\" after {} min", protocol_->name, protocol_->sessionDurationMin);
            finishTrial();
            finish(SessionState::Completed);
            return;
        }

        trial_->update(context_);

        if (context_.completed()) {
            if (finishTrial()) {
                trialType_ = trialType_ == TrialType::Training ? TrialType::Interval : TrialType::Training;
                startTrial();
            } else {
                // Recording failed, e.g. the disk is full. Trials already written are kept.
                spdlog::error("[Session] Stopping \"{}\", unable to record trials", protocol_->name);
                finish(SessionState::Stopped);
            }
        } else if (statistics_ != before) {
            publishState();
        }
    } catch (const std::exception& error) {
        stopOnError(error);
    }
}

void SessionRunner::stopOnError(const std::exception& error) {
    spdlog::error("[Session] Stopping \"{}\" after an error in trial {}: {}", protocol_->name, trialNum_, error.what());
    if (trial_) {
        finishTrial();
    }
    finish(SessionState::Stopped);
}

void SessionRunner::publishState() const {
    nlohmann::json trial = nullptr;
    if (running()) {
        trial = {
            {"trial_num", trialNum_},
            {"trial_type", trialTypeName(trialType_)},
            {"elapsed_ms", context_.elapsed().count()},
        };
    }

    reporter_({
        {"type", "session_state"},
        {"state", sessionStateName(state_)},
        {"protocol_name", protocol_ ? protocol_->name : ""},
        {"subject", subject_},
        {"session_path", writer_.sessionPath()},
        {"session_elapsed_ms", elapsedMs()},
        {"trial", trial},
        {"statistics", statistics_},
    });
}

void SessionRunner::publishTrialRecords() const {
    for (const nlohmann::json& message : trialRecords_) {
        reporter_(message);
    }
}

void SessionRunner::startTrial() {
    if (trialType_ == TrialType::Training) {
        const auto correction = biasCorrection(protocol_->stage.response.biasCorrection, leftPresses_, rightPresses_);
        if (correction) {
            spdlog::info("[Session] Trial {}: bias correction after {} left and {} right lever presses, only the {} "
                         "lever is rewarded",
                         trialNum_, leftPresses_, rightPresses_, correction == Choice::Left ? "left" : "right");
        }
        leftPresses_ = 0;
        rightPresses_ = 0;
        trial_ = std::make_unique<StageTrial>(correction);
    } else {
        trial_ = std::make_unique<IntervalTrial>();
    }
    context_.begin(protocol_->stage, trialType_, trialNum_, startedAt_);
    trial_->begin(context_);
    spdlog::info("[Session] Trial {}: {}", trialNum_, trialTypeName(trialType_));
    publishState();
}

bool SessionRunner::finishTrial() {
    const TrialRecord record = context_.finish();
    trial_.reset();
    leftPresses_ += record.leftLeverPresses;
    rightPresses_ += record.rightLeverPresses;

    bool written = true;
    try {
        writer_.writeTrial(record);
    } catch (const std::exception& error) {
        spdlog::error("[Storage] Unable to record trial {}: {}", record.trialNum, error.what());
        written = false;
    }

    trialRecords_.push_back({{"type", "trial_record"},
                             {"trial", trialsTableRow(record)},
                             {"states", statesTimestamps(record)},
                             {"events", record.events}});
    reporter_(trialRecords_.back());

    const auto code = [](std::optional<int> value) { return value ? std::to_string(*value) : "NaN"; };
    spdlog::info("[Session] Trial {} finished after {:.3f}s, choice: {}, feedback: {}", record.trialNum,
                 record.endTime - record.startTime, code(iblCode(record.choice)), code(iblCode(record.feedbackType)));
    trialNum_++;
    return written;
}

void SessionRunner::finish(SessionState state) {
    finalElapsed_ = std::chrono::duration_cast<Milliseconds>(Clock::now() - startedAt_);
    context_.reset();
    try {
        writer_.close(state, statistics_);
    } catch (const std::exception& error) {
        spdlog::error("[Storage] Unable to close the session: {}", error.what());
    }
    displays_.stopStimuli();
    state_ = state;
    publishState();
}

int SessionRunner::elapsedMs() const {
    if (running()) {
        return static_cast<int>(std::chrono::duration_cast<Milliseconds>(Clock::now() - startedAt_).count());
    }
    return static_cast<int>(finalElapsed_.count());
}
