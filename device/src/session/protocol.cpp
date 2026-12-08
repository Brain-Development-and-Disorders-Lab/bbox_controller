#include "session/protocol.h"

#include <stdexcept>
#include <utility>

#include "hardware/channels.h"

namespace {
    constexpr const char* kFormat = "bbox-protocol";
    constexpr int kFormatVersion = 1;

    /// Checks the values the device relies on, so a protocol not from the dashboard cannot set a negative or
    /// unbounded duration
    /// @param context Where the parameters came from, for the error message
    /// @throws std::invalid_argument if a value is out of range
    void validate(const Parameters& parameters, const std::string& context) {
        const std::pair<const char*, int> values[] = {
            {"iti_minimum_ms", parameters.iti_minimum_ms},       {"iti_maximum_ms", parameters.iti_maximum_ms},
            {"response_limit_ms", parameters.response_limit_ms}, {"cue_minimum_ms", parameters.cue_minimum_ms},
            {"cue_maximum_ms", parameters.cue_maximum_ms},       {"hold_minimum_ms", parameters.hold_minimum_ms},
            {"hold_maximum_ms", parameters.hold_maximum_ms},     {"valve_open_ms", parameters.valve_open_ms},
            {"punishment_ms", parameters.punishment_ms},
        };
        for (const auto& [name, value] : values) {
            if (value < 0) {
                throw std::invalid_argument(context + ": " + name + " must not be negative");
            }
        }

        const std::pair<const char*, bool> ranges[] = {
            {"iti", parameters.iti_minimum_ms <= parameters.iti_maximum_ms},
            {"cue", parameters.cue_minimum_ms <= parameters.cue_maximum_ms},
            {"hold", parameters.hold_minimum_ms <= parameters.hold_maximum_ms},
        };
        for (const auto& [name, ordered] : ranges) {
            if (!ordered) {
                throw std::invalid_argument(context + ": " + name + " minimum is greater than its maximum");
            }
        }

        if (Milliseconds(parameters.valve_open_ms) > kMaxPulse) {
            throw std::invalid_argument(context + ": valve_open_ms exceeds " + std::to_string(kMaxPulse.count()) +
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
    protocol.parameters = defaults.get<Parameters>();
    validate(protocol.parameters, "parameters");

    const auto& timeline = data.at("timeline");
    protocol.loop = timeline.value("loop", false);
    for (const auto& entry : timeline.at("items")) {
        TimelineItem item;
        item.id = entry.at("id").get<std::string>();
        item.type = parseTrialType(entry.at("type").get<std::string>());
        item.description = entry.value("description", "");
        item.repeat = entry.value("repeat", 1);
        if (item.type == TrialType::Training) {
            item.stage = entry.at("stage").get<int>();
        } else {
            item.durationMs = entry.at("duration_ms").get<int>();
            if (item.durationMs < 0) {
                throw std::invalid_argument("timeline item \"" + item.id + "\": duration_ms must not be negative");
            }
        }

        // Overrides are a partial set of parameters, so merge them over the protocol's before converting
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
    return protocol;
}
