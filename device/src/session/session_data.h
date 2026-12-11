#pragma once

#include <array>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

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

// A training trial runs the protocol's stage, and an interval trial its inter-trial interval. The two alternate.
enum class TrialType { Training, Interval };

/// Name used in messages and session data, e.g. "training"
inline const char* trialTypeName(TrialType type) {
    return type == TrialType::Training ? "training" : "interval";
}

// A dashboard build, sent with `session_start` and recorded in the task settings file
struct SoftwareBuild {
    std::string version;
    // Commit the build is from, or `development` for builds outside the release workflow
    std::string commit;
};

// Running totals for the active session, sent in `session_state` and recorded in the task settings file
struct Statistics {
    int n_trials = 0;
    int n_correct_trials = 0;
    int n_rewards = 0;
};

inline bool operator==(const Statistics& a, const Statistics& b) {
    return std::tie(a.n_trials, a.n_correct_trials, a.n_rewards) ==
           std::tie(b.n_trials, b.n_correct_trials, b.n_rewards);
}

inline bool operator!=(const Statistics& a, const Statistics& b) {
    return !(a == b);
}

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Statistics, n_trials, n_correct_trials, n_rewards)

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
    TrialType type = TrialType::Training;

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
    double rewardValveTime = 0.0;          // Total seconds of valve opening requested for rewards
    std::optional<double> valveOpenTime;   // The first time the water valve opened
    std::optional<double> rewardLickTime;  // The lick that collected the reward

    std::optional<std::string> stimSide;  // "left" or "right", empty if no stimulus was shown
    std::optional<Choice> correctChoice;  // The only lever rewarded, empty if any response is rewarded

    int nosePokes = 0;
    int leftLeverPresses = 0;
    int rightLeverPresses = 0;
    std::vector<double> lickTimes;  // Seconds from session start of every lick (nose poke) recorded in the trial

    std::vector<std::pair<std::string, std::array<double, 2>>> states;  // In the order entered
    std::map<std::string, std::vector<double>> events;
    nlohmann::json stimuli = nlohmann::json::array();
};
