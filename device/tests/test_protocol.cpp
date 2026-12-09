#include <stdexcept>

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include "hardware/channels.h"
#include "session/protocol.h"

namespace {
    /// A valid protocol with one training item and one interval
    nlohmann::json validProtocol() {
        return {
            {"format", "bbox-protocol"},
            {"format_version", 1},
            {"metadata", {{"name", "Test protocol"}}},
            {"parameters",
             {{"session_duration_min", 60},
              {"reaction_window_ms", 0},
              {"reward_retrieval_ms", 2000},
              {"inter_trial_interval_ms", 1000},
              {"water_reward_ms", 100}}},
            {"timeline",
             {{"loop", true},
              {"items",
               {{{"id", "stage_1_1"}, {"type", "training"}, {"stage", 1}, {"repeat", 3}},
                {{"id", "interval_1"}, {"type", "interval"}, {"parameters", {{"inter_trial_interval_ms", 2000}}}}}}}},
        };
    }
}

TEST_CASE("parseProtocol reads a valid protocol") {
    const Protocol protocol = parseProtocol(validProtocol());
    CHECK(protocol.source == validProtocol());

    CHECK(protocol.name == "Test protocol");
    CHECK(protocol.loop);
    CHECK(protocol.sessionDurationMin == 60);
    CHECK(protocol.parameters.water_reward_ms == 100);
    REQUIRE(protocol.items.size() == 2);

    const TimelineItem& training = protocol.items[0];
    CHECK(training.id == "stage_1_1");
    CHECK(training.type == TrialType::Training);
    CHECK(training.stage == 1);
    CHECK(training.repeat == 3);
    CHECK(training.parameters.reaction_window_ms == 0);
    CHECK(training.parameters.reward_retrieval_ms == 2000);

    const TimelineItem& interval = protocol.items[1];
    CHECK(interval.type == TrialType::Interval);
    CHECK_FALSE(interval.stage);
    CHECK(interval.parameters.inter_trial_interval_ms == 2000);
    CHECK(interval.repeat == 1);
}

TEST_CASE("parseProtocol merges an item's parameter overrides over the protocol's") {
    auto data = validProtocol();
    data["timeline"]["items"][0]["parameters"] = {{"water_reward_ms", 250}, {"reaction_window_ms", 60000},
                                                  {"reward_retrieval_ms", 0}};

    const Protocol protocol = parseProtocol(data);
    const Parameters& parameters = protocol.items[0].parameters;
    CHECK(parameters.water_reward_ms == 250);
    CHECK(parameters.reaction_window_ms == 60000);
    CHECK(parameters.reward_retrieval_ms == 0);
    CHECK(parameters.inter_trial_interval_ms == 1000);
    CHECK(protocol.parameters.water_reward_ms == 100);
}

TEST_CASE("parseProtocol rejects other formats and versions") {
    auto data = validProtocol();

    SUBCASE("Earlier format name") {
        data["format"] = "bbox-experiment";
    }
    SUBCASE("Missing format") {
        data.erase("format");
    }
    SUBCASE("Newer version") {
        data["format_version"] = 2;
    }

    CHECK_THROWS_AS(parseProtocol(data), std::invalid_argument);
}

TEST_CASE("parseProtocol rejects a malformed timeline") {
    auto data = validProtocol();
    auto& items = data["timeline"]["items"];

    SUBCASE("Empty timeline") {
        items = nlohmann::json::array();
    }
    SUBCASE("Repeat below 1") {
        items[0]["repeat"] = 0;
    }
    SUBCASE("Unknown item type") {
        items[0]["type"] = "probe";
    }
    SUBCASE("Negative interval duration") {
        items[1]["parameters"]["inter_trial_interval_ms"] = -1;
    }

    CHECK_THROWS_AS(parseProtocol(data), std::invalid_argument);
}

TEST_CASE("parseProtocol rejects missing or mistyped fields") {
    auto data = validProtocol();

    SUBCASE("Training item without a stage") {
        data["timeline"]["items"][0].erase("stage");
    }
    SUBCASE("Missing parameter") {
        data["parameters"].erase("water_reward_ms");
    }
    SUBCASE("Missing session duration") {
        data["parameters"].erase("session_duration_min");
    }
    SUBCASE("Parameter of the wrong type") {
        data["parameters"]["water_reward_ms"] = "100";
    }

    CHECK_THROWS_AS(parseProtocol(data), nlohmann::json::exception);
}

TEST_CASE("parseProtocol rejects out-of-range parameters") {
    auto data = validProtocol();

    SUBCASE("Negative value") {
        data["parameters"]["inter_trial_interval_ms"] = -1;
    }
    SUBCASE("Negative limit") {
        data["parameters"]["reward_retrieval_ms"] = -1;
    }
    SUBCASE("Session duration of zero") {
        data["parameters"]["session_duration_min"] = 0;
    }
    SUBCASE("Water reward longer than the limit") {
        data["parameters"]["water_reward_ms"] = kMaxPulse.count() + 1;
    }
    SUBCASE("Override out of range") {
        data["timeline"]["items"][0]["parameters"] = {{"reaction_window_ms", -1}};
    }

    CHECK_THROWS_AS(parseProtocol(data), std::invalid_argument);
}

TEST_CASE("parseProtocol accepts the longest allowed water reward") {
    auto data = validProtocol();
    data["parameters"]["water_reward_ms"] = kMaxPulse.count();
    CHECK(parseProtocol(data).parameters.water_reward_ms == kMaxPulse.count());
}
