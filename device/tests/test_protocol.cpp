// Protocol files sent by the dashboard

#include <functional>
#include <vector>

#include <doctest/doctest.h>

#include "hardware/channels.h"
#include "session/protocol.h"

namespace {
    nlohmann::json validProtocol() {
        return {
            {"format", "bbox-protocol"},
            {"format_version", 2},
            {"metadata", {{"name", "Correct lever"}}},
            {"session_duration_min", 45},
            {"stage",
             {
                 {"stimulus", "vertical_and_horizontal"},
                 {"response",
                  {{"accept", "correct_lever"},
                   {"response_window_ms", 3000},
                   {"lever_lights", true},
                   {"port_light", false},
                   {"bias_correction", {{"enabled", false}, {"max_presses", 4}}}}},
                 {"reward",
                  {{"valve_time_ms", 40},
                   {"retrieval_ms", 5000},
                   {"keep_stimulus", true},
                   {"lever_lights", false},
                   {"port_light", true}}},
                 {"error_timeout", {{"enabled", true}, {"duration_ms", 2000}}},
                 {"inter_trial_interval_ms", 1500},
             }},
        };
    }
}

TEST_CASE("A valid protocol is parsed into its stage") {
    const nlohmann::json data = validProtocol();
    const Protocol protocol = parseProtocol(data);

    CHECK(protocol.name == "Correct lever");
    CHECK(protocol.sessionDurationMin == 45);
    CHECK(protocol.source == data);

    const Stage& stage = protocol.stage;
    CHECK(stage.stimulus == StageStimulus::VerticalAndHorizontal);
    CHECK(stage.response.accept == StageResponse::Accept::CorrectLever);
    CHECK(stage.response.responseWindowMs == 3000);
    CHECK(stage.response.outputs.leverLights);
    CHECK_FALSE(stage.response.outputs.portLight);
    CHECK_FALSE(stage.response.biasCorrection.enabled);
    CHECK(stage.response.biasCorrection.maxPresses == 4);
    CHECK(stage.reward.valveTimeMs == 40);
    CHECK(stage.reward.retrievalMs == 5000);
    CHECK(stage.reward.keepStimulus);
    CHECK_FALSE(stage.reward.outputs.leverLights);
    CHECK(stage.reward.outputs.portLight);
    CHECK(stage.errorTimeout.enabled);
    CHECK(stage.errorTimeout.durationMs == 2000);
    CHECK(stage.interTrialIntervalMs == 1500);
}

TEST_CASE("Invalid protocols are rejected") {
    struct Case {
        const char* name;
        std::function<void(nlohmann::json&)> change;
    };
    const std::vector<Case> cases = {
        {"another format", [](nlohmann::json& p) { p["format"] = "other"; }},
        {"another format version", [](nlohmann::json& p) { p["format_version"] = 1; }},
        {"a missing field", [](nlohmann::json& p) { p["stage"].erase("reward"); }},
        {"a field of the wrong type", [](nlohmann::json& p) { p["stage"]["reward"]["keep_stimulus"] = "yes"; }},
        {"an unknown name", [](nlohmann::json& p) { p["stage"]["response"]["accept"] = "nose_poke"; }},
        {"a fractional number", [](nlohmann::json& p) { p["stage"]["inter_trial_interval_ms"] = 1.5; }},
        {"a boolean number", [](nlohmann::json& p) { p["stage"]["inter_trial_interval_ms"] = true; }},
        {"a number outside int", [](nlohmann::json& p) { p["stage"]["inter_trial_interval_ms"] = 3000000000u; }},
        {"a negative duration", [](nlohmann::json& p) { p["stage"]["response"]["response_window_ms"] = -1; }},
        {"a session duration of 0", [](nlohmann::json& p) { p["session_duration_min"] = 0; }},
        {"a valve time of 0", [](nlohmann::json& p) { p["stage"]["reward"]["valve_time_ms"] = 0; }},
        {"a valve time over kMaxPulse",
         [](nlohmann::json& p) { p["stage"]["reward"]["valve_time_ms"] = kMaxPulse.count() + 1; }},
        {"an enabled error timeout of 0 ms",
         [](nlohmann::json& p) { p["stage"]["error_timeout"]["duration_ms"] = 0; }},
        {"the correct lever without a stimulus", [](nlohmann::json& p) { p["stage"]["stimulus"] = "none"; }},
        {"vertical_and_horizontal without correct_lever",
         [](nlohmann::json& p) { p["stage"]["response"]["accept"] = "any_lever"; }},
        {"max_presses of 0", [](nlohmann::json& p) { p["stage"]["response"]["bias_correction"]["max_presses"] = 0; }},
        {"bias correction with the correct lever",
         [](nlohmann::json& p) { p["stage"]["response"]["bias_correction"]["enabled"] = true; }},
        {"bias correction without a response",
         [](nlohmann::json& p) {
             p["stage"]["response"]["accept"] = "none";
             p["stage"]["response"]["bias_correction"]["enabled"] = true;
         }},
    };

    for (const Case& invalid : cases) {
        CAPTURE(invalid.name);
        nlohmann::json data = validProtocol();
        invalid.change(data);
        CHECK_THROWS(parseProtocol(data));
    }
}
