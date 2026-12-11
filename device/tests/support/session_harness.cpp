#include "support/session_harness.h"

#include <memory>

SessionHarness::SessionHarness()
    : gpio(std::make_unique<FakeGpioBackend>(hardware_)),
      session(gpio, displays, dataRoot_.path(),
              [this](const nlohmann::json& message) { messages_.push_back(message); }, kSeed) {
    REQUIRE(gpio.open());
}

void SessionHarness::start(const Stage& stage, int sessionDurationMin) {
    Protocol protocol;
    protocol.name = "Test";
    protocol.sessionDurationMin = sessionDurationMin;
    protocol.stage = stage;
    stage_ = stage;
    REQUIRE(session.start(protocol, "M001", DisplaySettings{}, SoftwareBuild{"1.4.0", "development"}));
}

void SessionHarness::run(Milliseconds duration) {
    for (Milliseconds elapsed{0}; elapsed < duration; elapsed += Milliseconds(1)) {
        time_.advance(Milliseconds(1));
        waitForValve();
        gpio.poll();
        session.update();
    }
}

std::vector<nlohmann::json> SessionHarness::messages(const std::string& type) const {
    std::vector<nlohmann::json> matching;
    for (const nlohmann::json& message : messages_) {
        if (message["type"] == type) {
            matching.push_back(message);
        }
    }
    return matching;
}

std::vector<nlohmann::json> SessionHarness::trials() const {
    std::vector<nlohmann::json> rows;
    for (const nlohmann::json& record : messages("trial_record")) {
        rows.push_back(record["trial"]);
    }
    return rows;
}

std::filesystem::path SessionHarness::sessionFolder() const {
    const std::vector<nlohmann::json> states = messages("session_state");
    REQUIRE_FALSE(states.empty());
    return dataRoot_.path() / states.back()["session_path"].get<std::string>();
}

void SessionHarness::waitForValve() const {
    const Clock::time_point deadline = hardware_.switchedOnAt[static_cast<size_t>(Output::WaterValve)] +
                                       Milliseconds(stage_.reward.valveTimeMs);
    if (Clock::now() >= deadline) {
        waitUntil([this] { return !gpio.pulsing(Output::WaterValve); });
    }
}
