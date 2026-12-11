#pragma once

#include <string>

#include <nlohmann/json.hpp>

// Task protocol files sent by the dashboard, the format is defined in `dashboard/src/lib/protocol.ts`. A protocol
// defines one stage, run as a trial followed by an inter-trial interval, repeated until the session duration has passed.

// What is shown at stimulus onset.
// `VerticalOnly`: vertical bars on a random display, the other blank. Correct lever is on the same side.
// `VerticalAndHorizontal`: one of four equally likely cases — vertical bars on a random display (correct lever same
// side), or horizontal bars on a random display (correct lever opposite side). Requires `CorrectLever`.
enum class StageStimulus { None, VerticalOnly, VerticalAndHorizontal };

// Outputs switched on for the length of a phase
struct PhaseOutputs {
    bool leverLights = false;
    bool portLight = false;
};

// Bias correction, for `AnyLever` only. When one lever is pressed at least `maxPresses` times from the start of a
// training trial to the end of its interval, and the other lever is not, the next training trial rewards only the
// opposite lever. Only that one trial is corrected.
struct StageBiasCorrection {
    bool enabled = false;
    int maxPresses = 1;  // At least 1
};

// The response that earns the reward. With `None`, the reward is delivered at onset, the trial has no response phase,
// and the window and outputs are unused.
struct StageResponse {
    enum class Accept { None, AnyLever, CorrectLever };

    Accept accept = Accept::None;
    int responseWindowMs = 0;  // 0 is unlimited
    PhaseOutputs outputs;
    StageBiasCorrection biasCorrection;
};

// Water delivered after a correct response, or at onset, then available until a lick or the retrieval window ends
struct StageReward {
    int valveTimeMs = 1;
    int retrievalMs = 0;        // 0 is unlimited
    bool keepStimulus = false;  // The stimulus stays on until reward retrieval ends, otherwise it clears at the response
    PhaseOutputs outputs;
};

// A timeout after an error, with all outputs off and the displays blank
struct StageErrorTimeout {
    bool enabled = false;
    int durationMs = 0;
};

struct Stage {
    StageStimulus stimulus = StageStimulus::VerticalOnly;
    StageResponse response;
    StageReward reward;
    StageErrorTimeout errorTimeout;
    int interTrialIntervalMs = 0;
};

struct Protocol {
    std::string name;
    int sessionDurationMin = 0;
    Stage stage;
    nlohmann::json source;  // The protocol file as received, saved unchanged with the session
};

/// An integer field of a message or protocol. `get<int>()` alone would truncate a fraction, wrap a value outside `int`,
/// and read a boolean as 0 or 1.
/// @throws nlohmann::json::exception if the field is missing or not a number
/// @throws std::invalid_argument if it is a boolean, has a fraction, or is outside the range of `int`
int wholeNumber(const nlohmann::json& object, const char* field);

/// Parses a protocol file
/// @throws nlohmann::json::exception if a field is missing or of the wrong type
/// @throws std::invalid_argument if the format is not supported, a name is unknown, a number that must be whole is a
/// boolean, has a fraction, or is outside the range of `int`, the session duration is not positive, a duration is
/// negative, `valve_time_ms` is not between 1 ms and `kMaxPulse`, an enabled error timeout has no duration, the
/// correct lever is required without a stimulus, `max_presses` is below 1, or bias correction is enabled without
/// `any_lever`
Protocol parseProtocol(const nlohmann::json& data);
