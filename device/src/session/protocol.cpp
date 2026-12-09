#include "session/protocol.h"

#include <stdexcept>
#include <utility>

#include "hardware/channels.h"

namespace {
    constexpr const char* kFormat = "bbox-protocol";
    constexpr int kFormatVersion = 1;

    /// Checks the values the device relies on: no negative durations, and `water_reward_ms` at most `kMaxPulse`
    /// @param context Where the parameters came from, for the error message
    /// @throws std::invalid_argument if a value is out of range
    void validate(const Parameters& parameters, const std::string& context) {
        const std::pair<const char*, int> values[] = {
            {"reaction_window_ms", parameters.reaction_window_ms},
            {"reward_retrieval_ms", parameters.reward_retrieval_ms},
            {"inter_trial_interval_ms", parameters.inter_trial_interval_ms},
            {"water_reward_ms", parameters.water_reward_ms},
        };
        for (const auto& [name, value] : values) {
            if (value < 0) {
                throw std::invalid_argument(context + ": " + name + " must not be negative");
            }
        }

        if (Milliseconds(parameters.water_reward_ms) > kMaxPulse) {
            throw std::invalid_argument(context + ": water_reward_ms exceeds " + std::to_string(kMaxPulse.count()) +
                                        " ms");
        }
    }

    TrialType parseTrialType(const std::string& name) {
        for (TrialType type : {TrialType::Training, TrialType::Interval}) {
            if (name == trialTypeName(type)) {
                return type;
            }
        }
        throw std::invalid_argument("unknown trial type \"" + name + "\"");
    }
}

std::optional<Milliseconds> limit(int ms) {
    return ms > 0 ? std::optional<Milliseconds>(ms) : std::nullopt;
}

const char* trialTypeName(TrialType type) {
    switch (type) {
        case TrialType::Training:
            return "training";
        case TrialType::Interval:
            break;
    }
    return "interval";
}

Protocol parseProtocol(const nlohmann::json& data) {
    const std::string format = data.value("format", "");
    if (format != kFormat) {
        throw std::invalid_argument("not a protocol file");
    }
    if (const int version = data.value("format_version", 0); version != kFormatVersion) {
        throw std::invalid_argument("unsupported format version " + std::to_string(version));
    }

    Protocol protocol;
    protocol.name = data.at("metadata").at("name").get<std::string>();
    const nlohmann::json& defaults = data.at("parameters");
    protocol.sessionDurationMin = defaults.at("session_duration_min").get<int>();
    if (protocol.sessionDurationMin < 1) {
        throw std::invalid_argument("parameters: session_duration_min must be positive");
    }
    protocol.parameters = defaults.get<Parameters>();
    validate(protocol.parameters, "parameters");

    const auto& timeline = data.at("timeline");
    protocol.loop = timeline.value("loop", false);
    for (const auto& entry : timeline.at("items")) {
        TimelineItem item;
        item.id = entry.at("id").get<std::string>();
        item.type = parseTrialType(entry.at("type").get<std::string>());
        item.repeat = entry.value("repeat", 1);
        if (item.type == TrialType::Training) {
            item.stage = entry.at("stage").get<int>();
        } else {
            item.durationMs = entry.at("duration_ms").get<int>();
            if (item.durationMs < 0) {
                throw std::invalid_argument("timeline item \"" + item.id + "\": duration_ms must not be negative");
            }
        }

        // Overrides are a partial set of parameters, merged over the protocol's before converting
        nlohmann::json parameters = defaults;
        if (entry.contains("parameters")) {
            parameters.update(entry.at("parameters"));
        }
        item.parameters = parameters.get<Parameters>();
        validate(item.parameters, "timeline item \"" + item.id + "\"");

        if (item.repeat < 1) {
            throw std::invalid_argument("timeline item \"" + item.id + "\" must repeat at least once");
        }
        protocol.items.push_back(std::move(item));
    }

    if (protocol.items.empty()) {
        throw std::invalid_argument("timeline is empty");
    }
    protocol.source = data;
    return protocol;
}
