// Running a session: trial order, statistics, the end of the session, and messages to the dashboard

#include <string>

#include <doctest/doctest.h>

#include "support/session_harness.h"

using namespace std::chrono_literals;
using nlohmann::json;

namespace {
    // A lever press within 500 ms, then 50 ms of water and up to 1 s to lick, then a 100 ms interval
    Stage anyLeverStage() {
        Stage stage;
        stage.response.accept = StageResponse::Accept::AnyLever;
        stage.response.responseWindowMs = 500;
        stage.reward.valveTimeMs = 50;
        stage.reward.retrievalMs = 1000;
        stage.interTrialIntervalMs = 100;
        return stage;
    }
}

TEST_CASE_FIXTURE(SessionHarness, "Training and interval trials alternate, and completed training trials are counted") {
    start(anyLeverStage());
    run(100ms);
    press(Input::LeftLever);
    run(100ms);
    press(Input::NosePoke);
    run(10ms);   // Trial 0 is rewarded and ends at 210 ms
    run(790ms);  // Trial 1 is an interval, trial 2 an error, trial 3 an interval, and trial 4 is in progress
    session.stop();

    const std::vector<json> rows = trials();
    REQUIRE(rows.size() == 5);
    for (size_t i = 0; i < rows.size(); i++) {
        CAPTURE(i);
        CHECK(rows[i]["trialNum"] == i);
        CHECK(rows[i]["trialType"] == (i % 2 == 0 ? "training" : "interval"));
        CHECK(rows[i]["interrupted"] == (i == 4));
    }
    CHECK(rows[0]["feedbackType"] == 1);
    CHECK(rows[2]["feedbackType"] == -1);

    json state = messages("session_state").back();
    CHECK(state["state"] == "stopped");
    CHECK(state["statistics"] == json{{"n_trials", 2}, {"n_correct_trials", 1}, {"n_rewards", 1}});
}

TEST_CASE_FIXTURE(SessionHarness, "The trial in progress when a session ends is recorded as interrupted") {
    Stage stage = anyLeverStage();
    stage.response.responseWindowMs = 0;  // Unlimited: the first trial lasts until the session ends
    std::string endState;
    double endTime = 0.0;

    SUBCASE("Stopped") {
        start(stage);
        run(250ms);
        session.stop();
        endState = "stopped";
        endTime = 0.250;
    }
    SUBCASE("Completed after the session duration") {
        start(stage, 1);
        run(1min);
        endState = "completed";
        endTime = 60.0;
    }

    CHECK(messages("session_state").back()["state"] == endState);
    REQUIRE(trials().size() == 1);
    json trial = trials()[0];
    CHECK(trial["interrupted"] == true);
    CHECK(trial["intervals_1"] == endTime);

    // Recorded in the session files, not counted in the totals
    CHECK(readLines(sessionFolder() / "alf/_ibl_trials.table.csv").size() == 2);
    json settings = json::parse(readFile(sessionFolder() / "raw_task_data_00/_bbox_taskSettings.raw.json"));
    CHECK(settings["SESSION_END_STATE"] == endState);
    CHECK(settings["NTRIALS"] == 0);
}

TEST_CASE_FIXTURE(SessionHarness, "Each input change is sent to the dashboard with its trial and state") {
    start(anyLeverStage());
    run(100ms);
    press(Input::LeftLever);
    run(10ms);

    const std::vector<json> events = messages("input_event");
    REQUIRE(events.size() == 1);
    CHECK(events[0] == json{{"type", "input_event"},
                            {"event", "left_lever_on"},
                            {"time", 0.100},
                            {"trial_num", 0},
                            {"state", "response"}});
}
