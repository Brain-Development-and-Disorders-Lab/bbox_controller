#include "session/trial_context.h"

#include <algorithm>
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

bool Statistics::operator==(const Statistics& other) const {
    return n_trials == other.n_trials && n_correct_trials == other.n_correct_trials &&
           n_nose_pokes == other.n_nose_pokes && n_left_lever_presses == other.n_left_lever_presses &&
           n_right_lever_presses == other.n_right_lever_presses && n_rewards == other.n_rewards;
}

TrialContext::TrialContext(Gpio& gpio, DisplayManager& displays, Statistics& statistics)
    : gpio_(gpio), displays_(displays), statistics_(statistics) {}

bool TrialContext::pressed(Input input) const {
    return pressedAt_[index(input)].has_value();
}

std::optional<Clock::time_point> TrialContext::pressedAt(Input input) const {
    return pressedAt_[index(input)];
}

bool TrialContext::released(Input input) const {
    return releasedAt_[index(input)].has_value();
}

bool TrialContext::held(Input input) const {
    return gpio_.read(input);
}

bool TrialContext::anyLeverPressed() const {
    return pressed(Input::LeftLever) || pressed(Input::RightLever);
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

void TrialContext::showImage(DisplaySide side, const std::string& image) {
    displays_.showImage(side, image);
    recordStimulus(side, {{"action", "image"}, {"image", image}});
}

void TrialContext::fillDisplay(DisplaySide side, SDL_Color color) {
    displays_.fill(side, color);
    recordStimulus(side, {{"action", "fill"}, {"color", {color.r, color.g, color.b, color.a}}});
}

void TrialContext::clearDisplays(DisplaySide side) {
    displays_.clearStimuli(side);
    recordStimulus(side, {{"action", "clear"}});
}

void TrialContext::enterState(const std::string& state) {
    const double now = trialTime();
    if (!record_.states.empty() && std::isnan(record_.states.back().second[1])) {
        record_.states.back().second[1] = now;
    }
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

void TrialContext::respond(Choice choice, std::optional<Clock::time_point> time) {
    if (!record_.responseTime) {
        record_.responseTime = sessionTime(time.value_or(Clock::now()));
        record_.choice = static_cast<int>(choice);
    }
}

void TrialContext::deliverWater() {
    pulse(Output::WaterValve, Milliseconds(parameters().valve_open_ms));
    statistics_.n_rewards++;
    record_.rewardValveTime += parameters().valve_open_ms / 1000.0;
    if (!record_.feedbackType) {
        record_.feedbackTime = sessionTime();
        record_.feedbackType = 1;
    }
}

bool TrialContext::waterFlowing() const {
    return pulsing(Output::WaterValve);
}

void TrialContext::errorFeedback() {
    if (!record_.feedbackType) {
        record_.feedbackTime = sessionTime();
        record_.feedbackType = -1;
    }
    record_.events["error_feedback"].push_back(trialTime());
}

Milliseconds TrialContext::elapsed() const {
    return std::chrono::duration_cast<Milliseconds>(Clock::now() - startedAt_);
}

Milliseconds TrialContext::randomDuration(int minimumMs, int maximumMs) {
    std::uniform_int_distribution<int> distribution(minimumMs, std::max(minimumMs, maximumMs));
    return Milliseconds(distribution(random_));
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
    // Training trials without a response are no-go trials, intervals have no choice to make
    if (item.type == TrialType::Training) {
        record_.choice = static_cast<int>(Choice::NoGo);
    }

    // Changes before the trial, including switching everything off above, belong to no trial
    gpio_.takeOutputChanges();
    pressedAt_.fill(std::nullopt);
    releasedAt_.fill(std::nullopt);
    pendingStimuli_.clear();
}

void TrialContext::sample() {
    recordPresented();

    pressedAt_.fill(std::nullopt);
    releasedAt_.fill(std::nullopt);
    for (const InputChange& change : gpio_.inputChanges()) {
        // A change that began before the session, e.g. a lever already held when it started, is not part of it. A
        // change that began in the previous trial and was accepted in this one is recorded here, at a negative time.
        if (change.time < sessionStart_) {
            continue;
        }

        const size_t i = index(change.input);
        record_.events[std::string(kInputNames[i]) + (change.active ? "_on" : "_off")].push_back(
            trialTime(change.time));
        auto& first = change.active ? pressedAt_[i] : releasedAt_[i];
        if (!first) {
            first = change.time;
        }
        if (!change.active) {
            continue;
        }

        // Every press is counted, even several accepted in one frame
        switch (change.input) {
            case Input::NosePoke:
                statistics_.n_nose_pokes++;
                record_.nosePokes++;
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
    // Switch everything off first so those changes are recorded as part of this trial
    reset();
    recordOutputs();
    // Stimuli requested in this frame are never shown, `reset()` cleared them before the next frame. Their `time`
    // stays null.
    pendingStimuli_.clear();

    const double end = trialTime();
    if (!record_.states.empty() && std::isnan(record_.states.back().second[1])) {
        record_.states.back().second[1] = end;
    }
    record_.endTime = sessionTime();
    if (record_.stimOnTime && !record_.stimOffTime) {
        record_.stimOffTime = record_.endTime;
    }
    return std::move(record_);
}

void TrialContext::reset() {
    gpio_.resetOutputs();
    displays_.clearStimuli();
}

double TrialContext::sessionTime(Clock::time_point time) const {
    return std::chrono::duration<double>(time - sessionStart_).count();
}

double TrialContext::trialTime(Clock::time_point time) const {
    return std::chrono::duration<double>(time - startedAt_).count();
}

void TrialContext::recordOutputs() {
    for (const OutputChange& change : gpio_.takeOutputChanges()) {
        const size_t i = index(change.output);
        record_.events[std::string(kOutputNames[i]) + (change.on ? "_on" : "_off")].push_back(trialTime(change.time));
    }
}

void TrialContext::recordStimulus(DisplaySide side, nlohmann::json stimulus) {
    stimulus["requested_time"] = trialTime();
    stimulus["time"] = nullptr;  // Set once the frame showing it is presented
    stimulus["display"] = sideName(side);
    pendingStimuli_.push_back({record_.stimuli.size(), side, displays_.frameCount()});
    record_.stimuli.push_back(std::move(stimulus));
}

void TrialContext::recordPresented() {
    // Stimuli are pending in request order, so the presented ones are at the front
    const uint64_t frames = displays_.frameCount();
    auto it = pendingStimuli_.begin();
    for (; it != pendingStimuli_.end() && frames > it->frame; ++it) {
        // Empty if no display is open on that side, the stimulus was never shown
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
