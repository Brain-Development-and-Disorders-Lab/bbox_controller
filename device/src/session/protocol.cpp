#include "session/protocol.h"

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

#include "hardware/channels.h"

namespace {
    constexpr const char* kFormat = "bbox-protocol";
    constexpr int kFormatVersion = 2;

    /// The value of a field holding one of `names`
    /// @throws std::invalid_argument if the name is not one of `names`
    template <class Value>
    Value named(const nlohmann::json& object, const char* field,
                const std::vector<std::pair<const char*, Value>>& names) {
        const std::string name = object.at(field).get<std::string>();
        for (const auto& [candidate, value] : names) {
            if (name == candidate) {
                return value;
            }
        }
        throw std::invalid_argument(std::string(field) + ": unknown value \"" + name + "\"");
    }

    /// A duration field in milliseconds
    /// @throws std::invalid_argument if it is not a whole number or is negative
    int duration(const nlohmann::json& object, const char* field) {
        const int value = wholeNumber(object, field);
        if (value < 0) {
            throw std::invalid_argument(std::string(field) + " must not be negative");
        }
        return value;
    }

    PhaseOutputs parseOutputs(const nlohmann::json& phase) {
        return {phase.at("lever_lights").get<bool>(), phase.at("port_light").get<bool>()};
    }

    StageResponse parseResponse(const nlohmann::json& data) {
        StageResponse response;
        response.accept = named<StageResponse::Accept>(data, "accept",
                                                       {{"none", StageResponse::Accept::None},
                                                        {"any_lever", StageResponse::Accept::AnyLever},
                                                        {"correct_lever", StageResponse::Accept::CorrectLever}});
        response.responseWindowMs = duration(data, "response_window_ms");
        response.outputs = parseOutputs(data);

        const nlohmann::json& correction = data.at("bias_correction");
        response.biasCorrection.enabled = correction.at("enabled").get<bool>();
        response.biasCorrection.maxPresses = wholeNumber(correction, "max_presses");
        if (response.biasCorrection.maxPresses < 1) {
            throw std::invalid_argument("max_presses must be at least 1");
        }
        if (response.biasCorrection.enabled && response.accept != StageResponse::Accept::AnyLever) {
            throw std::invalid_argument("bias correction requires the any_lever response");
        }
        return response;
    }

    StageReward parseReward(const nlohmann::json& data) {
        StageReward reward;
        reward.valveTimeMs = duration(data, "valve_time_ms");
        if (reward.valveTimeMs < 1 || Milliseconds(reward.valveTimeMs) > kMaxPulse) {
            throw std::invalid_argument("valve_time_ms must be between 1 and " + std::to_string(kMaxPulse.count()) +
                                        " ms");
        }
        reward.retrievalMs = duration(data, "retrieval_ms");
        reward.keepStimulus = data.at("keep_stimulus").get<bool>();
        reward.outputs = parseOutputs(data);
        return reward;
    }

    StageErrorTimeout parseErrorTimeout(const nlohmann::json& data) {
        StageErrorTimeout timeout;
        timeout.enabled = data.at("enabled").get<bool>();
        timeout.durationMs = duration(data, "duration_ms");
        if (timeout.enabled && timeout.durationMs == 0) {
            throw std::invalid_argument("duration_ms must be positive when the error timeout is enabled");
        }
        return timeout;
    }
}

int wholeNumber(const nlohmann::json& object, const char* field) {
    const nlohmann::json& value = object.at(field);
    if (value.is_boolean() || value.is_number_float()) {
        throw std::invalid_argument(std::string(field) + " must be a whole number");
    }
    // `get()` throws nlohmann::json::exception if it is not a number
    constexpr int kMin = std::numeric_limits<int>::min();
    constexpr int kMax = std::numeric_limits<int>::max();
    const bool inRange = value.is_number_unsigned()
                             ? value.get<uint64_t>() <= static_cast<uint64_t>(kMax)
                             : value.get<int64_t>() >= kMin && value.get<int64_t>() <= kMax;
    if (!inRange) {
        throw std::invalid_argument(std::string(field) + " is out of range");
    }
    return value.get<int>();
}

Protocol parseProtocol(const nlohmann::json& data) {
    const std::string format = data.value("format", "");
    if (format != kFormat) {
        throw std::invalid_argument("not a protocol file");
    }
    if (const int version = wholeNumber(data, "format_version"); version != kFormatVersion) {
        throw std::invalid_argument("unsupported format version " + std::to_string(version));
    }

    Protocol protocol;
    protocol.name = data.at("metadata").at("name").get<std::string>();
    protocol.sessionDurationMin = wholeNumber(data, "session_duration_min");
    if (protocol.sessionDurationMin < 1) {
        throw std::invalid_argument("session_duration_min must be positive");
    }

    const nlohmann::json& stage = data.at("stage");
    protocol.stage.stimulus = named<StageStimulus>(stage, "stimulus",
                                                   {{"none", StageStimulus::None},
                                                    {"vertical_only", StageStimulus::VerticalOnly},
                                                    {"vertical_and_horizontal", StageStimulus::VerticalAndHorizontal}});
    protocol.stage.response = parseResponse(stage.at("response"));
    protocol.stage.reward = parseReward(stage.at("reward"));
    protocol.stage.errorTimeout = parseErrorTimeout(stage.at("error_timeout"));
    protocol.stage.interTrialIntervalMs = duration(stage, "inter_trial_interval_ms");

    // With VerticalAndHorizontal, horizontal bars mark the opposite side as correct (see correctChoice())
    if (protocol.stage.response.accept == StageResponse::Accept::CorrectLever &&
        protocol.stage.stimulus == StageStimulus::None) {
        throw std::invalid_argument("the correct lever response requires a stimulus");
    }
    if (protocol.stage.stimulus == StageStimulus::VerticalAndHorizontal &&
        protocol.stage.response.accept != StageResponse::Accept::CorrectLever) {
        throw std::invalid_argument("vertical_and_horizontal requires the correct_lever response");
    }

    protocol.source = data;
    return protocol;
}
