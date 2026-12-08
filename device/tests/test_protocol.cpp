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
             {{"iti_minimum_ms", 100},
              {"iti_maximum_ms", 1000},
              {"response_limit_ms", 1000},
              {"cue_minimum_ms", 5000},
              {"cue_maximum_ms", 10000},
              {"hold_minimum_ms", 100},
              {"hold_maximum_ms", 1000},
              {"valve_open_ms", 100},
              {"punishment_ms", 1000}}},
            {"timeline",
             {{"loop", true},
              {"items",
               {{{"id", "stage_1_1"}, {"type", "training"}, {"stage", 1}, {"repeat", 3}},
                {{"id", "interval_1"}, {"type", "interval"}, {"duration_ms", 2000}}}}}},
        };
    }
}

TEST_CASE("parseProtocol reads a valid protocol") {
    const Protocol protocol = parseProtocol(validProtocol());
    CHECK(protocol.source == validProtocol());

    CHECK(protocol.name == "Test protocol");
    CHECK(protocol.loop);
    CHECK(protocol.parameters.valve_open_ms == 100);
    REQUIRE(protocol.items.size() == 2);

    const TimelineItem& training = protocol.items[0];
    CHECK(training.id == "stage_1_1");
    CHECK(training.type == TrialType::Training);
    CHECK(training.stage == 1);
    CHECK(training.repeat == 3);
    CHECK(training.parameters.iti_maximum_ms == 1000);

    const TimelineItem& interval = protocol.items[1];
    CHECK(interval.type == TrialType::Interval);
    CHECK_FALSE(interval.stage);
    CHECK(interval.durationMs == 2000);
    CHECK(interval.repeat == 1);
}

TEST_CASE("parseProtocol merges an item's parameter overrides over the protocol's") {
    auto data = validProtocol();
    data["timeline"]["items"][0]["parameters"] = {{"valve_open_ms", 250}, {"iti_minimum_ms", 500}};

    const Protocol protocol = parseProtocol(data);
    const Parameters& parameters = protocol.items[0].parameters;
    CHECK(parameters.valve_open_ms == 250);
    CHECK(parameters.iti_minimum_ms == 500);
    CHECK(parameters.iti_maximum_ms == 1000);
    CHECK(protocol.parameters.valve_open_ms == 100);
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
        items[1]["duration_ms"] = -1;
    }

    CHECK_THROWS_AS(parseProtocol(data), std::invalid_argument);
}

TEST_CASE("parseProtocol rejects missing or mistyped fields") {
    auto data = validProtocol();

    SUBCASE("Training item without a stage") {
        data["timeline"]["items"][0].erase("stage");
    }
    SUBCASE("Missing parameter") {
        data["parameters"].erase("punishment_ms");
    }
    SUBCASE("Parameter of the wrong type") {
        data["parameters"]["valve_open_ms"] = "100";
    }

    CHECK_THROWS_AS(parseProtocol(data), nlohmann::json::exception);
}

TEST_CASE("parseProtocol rejects out-of-range parameters") {
    auto data = validProtocol();

    SUBCASE("Negative value") {
        data["parameters"]["punishment_ms"] = -1;
    }
    SUBCASE("Minimum above maximum") {
        data["parameters"]["iti_minimum_ms"] = 2000;
    }
    SUBCASE("Valve open longer than the limit") {
        data["parameters"]["valve_open_ms"] = kMaxPulse.count() + 1;
    }
    SUBCASE("Override out of range") {
        data["timeline"]["items"][0]["parameters"] = {{"hold_minimum_ms", 5000}};
    }

    CHECK_THROWS_AS(parseProtocol(data), std::invalid_argument);
}

TEST_CASE("parseProtocol accepts the longest allowed valve opening") {
    auto data = validProtocol();
    data["parameters"]["valve_open_ms"] = kMaxPulse.count();
    CHECK(parseProtocol(data).parameters.valve_open_ms == kMaxPulse.count());
}
