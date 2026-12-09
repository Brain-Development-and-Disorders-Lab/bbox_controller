#include "session/trial_context.h"

#include <cmath>
#include <limits>

namespace {
    constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

    size_t index(Input input) {
        return static_cast<size_t>(input);
    }

    size_t index(Output output) {
        return static_cast<size_t>(output);
    }

    const char* sideName(DisplaySide side) {
        switch (side) {
            case DisplaySide::Left:
                return "left";
            case DisplaySide::Right:
                return "right";
            case DisplaySide::Both:
                break;
        }
        return "both";
    }
}

TrialContext::TrialContext(Gpio& gpio, DisplayManager& displays, Statistics& statistics, Reporter reporter)
    : gpio_(gpio), displays_(displays), statistics_(statistics), reporter_(std::move(reporter)) {}

std::optional<Clock::time_point> TrialContext::pressedAt(Input input) const {
    return pressedAt_[index(input)];
}

void TrialContext::setOutput(Output output, bool on) {
    // A manual change overrides any pulse in progress
    gpio_.write(output, on);
    recordOutputs();
}

void TrialContext::pulse(Output output, Milliseconds duration) {
    // `Gpio` switches the output off at the deadline, between frames, and logs when it did
    gpio_.pulse(output, duration);
    recordOutputs();
}

bool TrialContext::pulsing(Output output) const {
    return gpio_.pulsing(output);
}

void TrialContext::showGrating(DisplaySide side, const Grating& grating) {
    validate(grating);
    displays_.showGrating(side, grating);
    if (!record_.stimOnTriggerTime) {
        record_.stimOnTriggerTime = sessionTime();
    }
    if (side != DisplaySide::Right && !record_.contrastLeft) {
        record_.contrastLeft = grating.contrast;
    }
    if (side != DisplaySide::Left && !record_.contrastRight) {
        record_.contrastRight = grating.contrast;
    }
    recordStimulus(side, {{"action", "grating"}, {"grating", grating}});
}

void TrialContext::clearDisplays(DisplaySide side) {
    displays_.clearStimuli(side);
    if (record_.stimOnTriggerTime && !record_.stimOffTriggerTime) {
        record_.stimOffTriggerTime = sessionTime();
    }
    recordStimulus(side, {{"action", "clear"}});
}

void TrialContext::enterState(const std::string& state) {
    const double now = trialTime();
    closeState(now);
    record_.states.push_back({state, {now, kNaN}});
}

Clock::time_point TrialContext::goCue() {
    const Clock::time_point now = Clock::now();
    if (!record_.goCueTime) {
        record_.goCueTime = sessionTime(now);
    }
    record_.events["go_cue"].push_back(trialTime(now));
    return now;
}

void TrialContext::respond(Clock::time_point time, std::optional<Choice> choice) {
    if (!record_.responseTime) {
        record_.responseTime = sessionTime(time);
        if (choice) {
            record_.choice = choice;
        }
    }
}

void TrialContext::recordCue(DisplaySide side, const std::string& hemisphere) {
    record_.cueSide = sideName(side);
    record_.cueHemisphere = hemisphere;
}

void TrialContext::setCorrectChoice(Choice choice) {
    record_.correctChoice = choice;
}

void TrialContext::deliverWater() {
    pulse(Output::WaterValve, Milliseconds(parameters().water_reward_ms));
    statistics_.n_rewards++;
    record_.rewardValveTime += parameters().water_reward_ms / 1000.0;
}

void TrialContext::rewardLick(Clock::time_point time) {
    if (!record_.rewardLickTime) {
        record_.rewardLickTime = sessionTime(time);
    }
}

void TrialContext::rewardFeedback() {
    if (!record_.feedbackType) {
        record_.feedbackTime = sessionTime();
        record_.feedbackType = Feedback::Reward;
    }
}

void TrialContext::errorFeedback() {
    if (!record_.feedbackType) {
        record_.feedbackTime = sessionTime();
        record_.feedbackType = Feedback::Error;
    }
    record_.events["error_feedback"].push_back(trialTime());
}

Milliseconds TrialContext::elapsed() const {
    return std::chrono::duration_cast<Milliseconds>(Clock::now() - startedAt_);
}

bool TrialContext::coinFlip() {
    return std::bernoulli_distribution(0.5)(random_);
}

void TrialContext::begin(const TimelineItem& item, int trialNum, int itemRepetition, Clock::time_point sessionStart) {
    reset();
    item_ = &item;
    sessionStart_ = sessionStart;
    startedAt_ = Clock::now();
    completed_ = false;

    record_ = {};
    record_.trialNum = trialNum;
    record_.itemId = item.id;
    record_.itemRepetition = itemRepetition;
    record_.type = item.type;
    record_.stage = item.stage;
    record_.parameters = item.parameters;
    record_.startTime = sessionTime();
    // Training trials start as no-go until `respond()` records a choice. Intervals have no choice.
    if (item.type == TrialType::Training) {
        record_.choice = Choice::NoGo;
    }

    // Output changes before the trial, including the switch-off by `reset()`, belong to no trial
    gpio_.takeOutputChanges();
    pressedAt_.fill(std::nullopt);
    pendingStimuli_.clear();
}

void TrialContext::sample() {
    recordPresented();

    pressedAt_.fill(std::nullopt);
    for (const InputChange& change : gpio_.inputChanges()) {
        // A change that began before the session, e.g. a lever already held when it started, is not part of it. A
        // change that began in the previous trial and was accepted in this one is recorded here, at a negative time.
        if (change.time < sessionStart_) {
            continue;
        }

        const size_t i = index(change.input);
        const std::string event = std::string(kInputNames[i]) + (change.active ? "_on" : "_off");
        record_.events[event].push_back(trialTime(change.time));
        reportInput(event, change.time);
        if (!change.active) {
            continue;
        }
        if (!pressedAt_[i]) {
            pressedAt_[i] = change.time;
        }

        // Every press is counted, even several accepted in one frame
        switch (change.input) {
            case Input::NosePoke:
                statistics_.n_nose_pokes++;
                record_.nosePokes++;
                record_.lickTimes.push_back(sessionTime(change.time));
                break;
            case Input::LeftLever:
                statistics_.n_left_lever_presses++;
                record_.leftLeverPresses++;
                break;
            case Input::RightLever:
                statistics_.n_right_lever_presses++;
                record_.rightLeverPresses++;
                break;
        }
    }

    // Also catches outputs changed outside the trial, such as by hardware tests or simulator keys
    recordOutputs();
}

TrialRecord TrialContext::finish() {
    // The switch-off is recorded as part of this trial
    reset();
    recordOutputs();
    // Stimuli requested in this frame are cleared by `reset()` before any frame shows them. Their `time` stays null.
    pendingStimuli_.clear();

    closeState(trialTime());
    record_.endTime = sessionTime();
    record_.interrupted = !completed_;
    if (record_.stimOnTriggerTime && !record_.stimOffTriggerTime) {
        record_.stimOffTriggerTime = record_.endTime;
    }
    if (record_.stimOnTime && !record_.stimOffTime) {
        record_.stimOffTime = record_.endTime;
    }

    // Only training trials that completed are counted. Intervals and interrupted trials are recorded but not counted.
    if (record_.type == TrialType::Training && completed_) {
        statistics_.n_trials++;
        if (record_.feedbackType == Feedback::Reward) {
            statistics_.n_correct_trials++;
        }
    }
    return std::move(record_);
}

void TrialContext::reset() {
    gpio_.resetOutputs();
    displays_.clearStimuli();
}

void TrialContext::closeState(double trialTime) {
    if (!record_.states.empty() && std::isnan(record_.states.back().second[1])) {
        record_.states.back().second[1] = trialTime;
    }
}

double TrialContext::sessionTime(Clock::time_point time) const {
    return std::chrono::duration<double>(time - sessionStart_).count();
}

double TrialContext::trialTime(Clock::time_point time) const {
    return std::chrono::duration<double>(time - startedAt_).count();
}

void TrialContext::recordOutputs() {
    for (const OutputChange& change : gpio_.takeOutputChanges()) {
        if (change.output == Output::WaterValve && change.on && !record_.valveOpenTime) {
            record_.valveOpenTime = sessionTime(change.time);
        }
        const size_t i = index(change.output);
        record_.events[std::string(kOutputNames[i]) + (change.on ? "_on" : "_off")].push_back(trialTime(change.time));
    }
}

void TrialContext::reportInput(const std::string& event, Clock::time_point time) const {
    const bool inState = !record_.states.empty() && std::isnan(record_.states.back().second[1]);
    reporter_({
        {"type", "input_event"},
        {"event", event},
        {"time", sessionTime(time)},
        {"trial_num", record_.trialNum},
        {"state", inState ? nlohmann::json(record_.states.back().first) : nlohmann::json(nullptr)},
    });
}

void TrialContext::recordStimulus(DisplaySide side, nlohmann::json stimulus) {
    stimulus["requested_time"] = trialTime();
    stimulus["time"] = nullptr;  // Set once the frame showing it is presented
    stimulus["display"] = sideName(side);
    pendingStimuli_.push_back({record_.stimuli.size(), side, displays_.frameCount()});
    record_.stimuli.push_back(std::move(stimulus));
}

void TrialContext::recordPresented() {
    // Stimuli are pending in request order. The presented ones are at the front.
    const uint64_t frames = displays_.frameCount();
    auto it = pendingStimuli_.begin();
    for (; it != pendingStimuli_.end() && frames > it->frame; ++it) {
        // Empty if no display is open on that side. The stimulus was not shown.
        const auto presented = displays_.presentedAt(it->side);
        if (!presented) {
            continue;
        }

        nlohmann::json& stimulus = record_.stimuli[it->index];
        const bool clearing = stimulus["action"] == "clear";
        if (!clearing && !record_.stimOnTime) {
            record_.stimOnTime = sessionTime(*presented);
        } else if (clearing && record_.stimOnTime && !record_.stimOffTime) {
            record_.stimOffTime = sessionTime(*presented);
        }
        stimulus["time"] = trialTime(*presented);
    }
    pendingStimuli_.erase(pendingStimuli_.begin(), it);
}
