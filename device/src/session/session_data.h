#pragma once

#include <array>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "session/protocol.h"

// The values recorded for a session and sent to the dashboard. They do not depend on the hardware or displays.

// The state of the session runner, as named in `session_state` messages and the task settings file
enum class SessionState { Idle, Running, Completed, Stopped };

/// Name used in messages and session data, e.g. "running"
inline const char* sessionStateName(SessionState state) {
    switch (state) {
        case SessionState::Idle:
            return "idle";
        case SessionState::Running:
            return "running";
        case SessionState::Completed:
            return "completed";
        case SessionState::Stopped:
            break;
    }
    return "stopped";
}

// Running totals for the active session, matching `SessionStatistics` in `dashboard/types/index.d.ts`
struct Statistics {
    int n_trials = 0;
    int n_correct_trials = 0;
    int n_nose_pokes = 0;
    int n_left_lever_presses = 0;
    int n_right_lever_presses = 0;
    int n_rewards = 0;
};

inline bool operator==(const Statistics& a, const Statistics& b) {
    const auto fields = [](const Statistics& s) {
        return std::tie(s.n_trials, s.n_correct_trials, s.n_nose_pokes, s.n_left_lever_presses,
                        s.n_right_lever_presses, s.n_rewards);
    };
    return fields(a) == fields(b);
}

inline bool operator!=(const Statistics& a, const Statistics& b) {
    return !(a == b);
}

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Statistics, n_trials, n_correct_trials, n_nose_pokes, n_left_lever_presses,
                                   n_right_lever_presses, n_rewards)

// The subject's response, coded as IBL's `trials.choice`
enum class Choice { Left = -1, NoGo = 0, Right = 1 };

// The feedback given for a response, coded as IBL's `trials.feedbackType`
enum class Feedback { Error = -1, Reward = 1 };

/// The IBL code of a choice or feedback, empty (NaN) if none was recorded
template <class Code>
std::optional<int> iblCode(const std::optional<Code>& value) {
    return value ? std::optional<int>(static_cast<int>(*value)) : std::nullopt;
}

// Everything recorded about one trial. Values use IBL's `trials` definitions, an empty optional is NaN (not
// applicable). `*Time` values are seconds from session start, the raw `states`, `events`, and `stimuli` are seconds
// from trial start like Bpod's.
struct TrialRecord {
    int trialNum = 0;  // From 0, across the whole session
    std::string itemId;
    int itemRepetition = 0;  // From 0, within the timeline item
    TrialType type = TrialType::Training;
    std::optional<int> stage;
    Parameters parameters;

    double startTime = 0.0;  // intervals_0
    double endTime = 0.0;    // intervals_1
    std::optional<double> stimOnTriggerTime;   // When the first grating was requested
    std::optional<double> stimOnTime;          // When the first grating was presented
    std::optional<double> stimOffTriggerTime;  // When the first clear after a grating was requested
    std::optional<double> stimOffTime;         // When the first clear after a grating was presented
    std::optional<double> contrastLeft;        // The first grating's contrast on each display, empty if none was shown
    std::optional<double> contrastRight;
    std::optional<double> goCueTime;
    std::optional<double> responseTime;
    std::optional<double> feedbackTime;
    std::optional<Choice> choice;          // Empty for intervals
    std::optional<Feedback> feedbackType;  // Empty when no feedback was given
    bool interrupted = false;              // Ended by the session stopping or completing before the trial completed
    std::optional<double> rewardVolume;    // uL, NaN until the water valve is calibrated
    double rewardValveTime = 0.0;          // Total seconds the valve was open for rewards
    std::optional<double> valveOpenTime;   // The first time the water valve opened
    std::optional<double> rewardLickTime;  // The lick that collected the reward

    std::optional<std::string> cueSide;        // "left" or "right", empty if no cue was shown
    std::optional<std::string> cueHemisphere;  // "same" or "opposite"
    std::optional<Choice> correctChoice;       // The only lever rewarded, empty if any response is rewarded

    int nosePokes = 0;
    int leftLeverPresses = 0;
    int rightLeverPresses = 0;
    std::vector<double> lickTimes;  // Seconds from session start of every lick (nose poke) recorded in the trial

    std::vector<std::pair<std::string, std::array<double, 2>>> states;  // In the order entered
    std::map<std::string, std::vector<double>> events;
    nlohmann::json stimuli = nlohmann::json::array();
};
