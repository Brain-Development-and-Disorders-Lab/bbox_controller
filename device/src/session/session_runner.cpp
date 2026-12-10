#include "session/session_runner.h"

#include <spdlog/spdlog.h>

#include "logging.h"

SessionRunner::SessionRunner(Gpio& gpio, DisplayManager& displays, std::filesystem::path dataRoot, Reporter reporter)
    : displays_(displays),
      dataRoot_(std::move(dataRoot)),
      reporter_(std::move(reporter)),
      context_(gpio, displays, statistics_, reporter_) {}

bool SessionRunner::start(Protocol protocol, std::string subject, const DisplaySettings& displaySettings) {
    if (subject.empty()) {
        spdlog::error("[Session] A subject is required to start a session");
        return false;
    }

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
    if (!writer_.open(dataRoot_, subject, protocol, display)) {
        displays_.stopStimuli();
        return false;
    }

    spdlog::info("[Session] Starting \"{}\" ({} timeline items{}, {} min) for subject {}", protocol.name,
                 protocol.items.size(), protocol.loop ? ", looping" : "", protocol.sessionDurationMin, subject);
    protocol_ = std::move(protocol);
    subject_ = std::move(subject);
    statistics_ = {};
    trialRecords_.clear();
    state_ = SessionState::Running;
    startedAt_ = Clock::now();
    itemIndex_ = 0;
    repetition_ = 0;
    trialNum_ = 0;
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
    // The interrupted trial is recorded and ends now
    finishTrial();
    finish(SessionState::Stopped);
}

void SessionRunner::update() {
    if (!running()) {
        return;
    }

    // The trial in progress is recorded as interrupted
    if (Clock::now() - startedAt_ >= std::chrono::minutes(protocol_->sessionDurationMin)) {
        logSuccess("[Session] Completed \"{}\" after {} min", protocol_->name, protocol_->sessionDurationMin);
        finishTrial();
        finish(SessionState::Completed);
        return;
    }

    try {
        const Statistics before = statistics_;
        context_.sample();
        trial_->update(context_);

        if (context_.completed()) {
            if (finishTrial()) {
                advance();
            } else {
                // Recording failed, e.g. the disk is full. Trials already written are kept.
                spdlog::error("[Session] Stopping \"{}\", trials can no longer be recorded", protocol_->name);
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
            {"item_id", protocol_->items[itemIndex_].id},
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
    const TimelineItem& item = protocol_->items[itemIndex_];
    trial_ = createTrial(item);
    context_.begin(item, trialNum_, repetition_, startedAt_);
    trial_->begin(context_);

    if (item.repeat > 1) {
        spdlog::info("[Session] Trial {}: \"{}\" ({}/{})", trialNum_, item.id, repetition_ + 1, item.repeat);
    } else {
        spdlog::info("[Session] Trial {}: \"{}\"", trialNum_, item.id);
    }
    publishState();
}

bool SessionRunner::finishTrial() {
    const TrialRecord record = context_.finish();
    trial_.reset();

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

void SessionRunner::advance() {
    if (++repetition_ < protocol_->items[itemIndex_].repeat) {
        startTrial();
        return;
    }

    repetition_ = 0;
    if (++itemIndex_ >= protocol_->items.size()) {
        if (!protocol_->loop) {
            logSuccess("[Session] Completed \"{}\"", protocol_->name);
            finish(SessionState::Completed);
            return;
        }
        spdlog::info("[Session] Timeline finished, looping");
        itemIndex_ = 0;
    }
    startTrial();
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
