#pragma once

#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "timing.h"

// Task protocol files sent by the dashboard, the format is defined in `dashboard/src/lib/protocol.ts`

// Training trial parameters, in milliseconds. A limit of 0 is no limit.
struct Parameters {
    int reaction_window_ms = 0;
    int reward_retrieval_ms = 0;
    int inter_trial_interval_ms = 0;  // Not used for timing, the dashboard's default duration of interval items
    int water_reward_ms = 0;
};

// Training trials are a task stage the subject responds to, intervals are a timed pause between them
enum class TrialType { Training, Interval };

/// Name used in protocol files and session data, e.g. "training"
const char* trialTypeName(TrialType type);

struct TimelineItem {
    std::string id;
    TrialType type = TrialType::Training;
    int repeat = 1;
    std::optional<int> stage;  // Training only, from 1
    int durationMs = 0;     // Interval only
    Parameters parameters;  // Protocol parameters with this item's overrides applied
};

struct Protocol {
    std::string name;
    int sessionDurationMin = 0;
    Parameters parameters;
    bool loop = false;
    std::vector<TimelineItem> items;
    nlohmann::json source;  // The protocol file as received, saved unchanged with the session
};

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Parameters, reaction_window_ms, reward_retrieval_ms, inter_trial_interval_ms,
                                   water_reward_ms)

/// A limit parameter as a `Timer` duration, empty for no limit (0)
std::optional<Milliseconds> limit(int ms);

/// Parses a protocol file, applying each timeline item's parameter overrides
/// @throws nlohmann::json::exception or std::invalid_argument if the protocol is malformed, the session duration is not
/// positive, a duration is negative, or `water_reward_ms` exceeds `kMaxPulse`
Protocol parseProtocol(const nlohmann::json& data);
