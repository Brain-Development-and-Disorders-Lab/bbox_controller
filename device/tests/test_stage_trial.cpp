// The stage's trial rules, see "Stage Trial" in docs/sessions-and-trials.md. Each test runs a session and checks the
// trial rows sent to the dashboard. Times are seconds from the session start.

#include <doctest/doctest.h>

#include "session/trials/stage_trial.h"
#include "support/session_harness.h"

using namespace std::chrono_literals;
using nlohmann::json;

namespace {
    // A lever press within 500 ms, then 50 ms of water and up to 1 s to lick, then a 100 ms interval
    Stage anyLeverStage() {
        Stage stage;
        stage.stimulus = StageStimulus::VerticalOnly;
        stage.response.accept = StageResponse::Accept::AnyLever;
        stage.response.responseWindowMs = 500;
        stage.reward.valveTimeMs = 50;
        stage.reward.retrievalMs = 1000;
        stage.interTrialIntervalMs = 100;
        return stage;
    }

    // A stage without a response phase: water at onset, then up to 1 s to lick
    Stage rewardAtOnsetStage() {
        Stage stage = anyLeverStage();
        stage.stimulus = StageStimulus::None;
        stage.response.accept = StageResponse::Accept::None;
        return stage;
    }

    // `anyLeverStage()`, correcting bias after 3 or more presses of one lever
    Stage biasCorrectionStage() {
        Stage stage = anyLeverStage();
        stage.response.biasCorrection = {true, 3};
        return stage;
    }

    /// The `States timestamps` of a state entered once
    json enteredOnce(double start, double end) {
        return json::array({json::array({start, end})});
    }
}

TEST_CASE_FIXTURE(SessionHarness, "A lever press after the go cue is rewarded, and a lick collects the reward") {
    start(anyLeverStage());
    run(100ms);
    press(Input::LeftLever);  // Accepted at 110 ms, water from 110 to 160 ms
    run(100ms);
    press(Input::NosePoke);  // Accepted at 210 ms
    run(10ms);

    REQUIRE(trials().size() == 1);
    json trial = trials()[0];
    CHECK(trial["goCue_times"] == 0.0);
    CHECK(trial["response_times"] == 0.100);
    CHECK(trial["choice"] == -1);
    CHECK(trial["feedbackType"] == 1);
    CHECK(trial["feedback_times"] == 0.110);
    CHECK(trial["valveOpen_times"] == 0.110);
    CHECK(trial["rewardValveTime"] == 0.050);
    CHECK(trial["rewardLick_times"] == 0.200);
    CHECK(trial["intervals_1"] == 0.210);
    CHECK(trial["interrupted"] == false);

    json record = messages("trial_record")[0];
    CHECK(record["states"].size() == 2);
    CHECK(record["states"]["response"] == enteredOnce(0.0, 0.110));
    CHECK(record["states"]["reward_retrieval"] == enteredOnce(0.110, 0.210));
    CHECK(record["events"]["water_valve_off"] == json::array({0.160}));
}

TEST_CASE_FIXTURE(SessionHarness, "No lever press within the response window is an error") {
    start(anyLeverStage());
    run(500ms);

    REQUIRE(trials().size() == 1);
    json trial = trials()[0];
    CHECK(trial["response_times"].is_null());
    CHECK(trial["choice"] == 0);
    CHECK(trial["feedbackType"] == -1);
    CHECK(trial["feedback_times"] == 0.500);
    CHECK(trial["valveOpen_times"].is_null());
    CHECK(trial["intervals_1"] == 0.500);
}

TEST_CASE_FIXTURE(SessionHarness, "A lever press that began before the go cue is not a response") {
    start(anyLeverStage());
    run(500ms);  // Trial 0 ends with an error, trial 1 is the interval until 600 ms
    run(95ms);
    press(Input::LeftLever);  // 5 ms before trial 2's go cue, accepted in trial 2
    run(505ms);               // Trial 2's response window ends at 1100 ms

    REQUIRE(trials().size() == 3);
    json trial = trials()[2];
    CHECK(trial["goCue_times"] == 0.600);
    CHECK(trial["leftLeverPresses"] == 1);
    CHECK(trial["response_times"].is_null());
    CHECK(trial["feedbackType"] == -1);
    CHECK(messages("trial_record")[2]["events"]["left_lever_on"] == json::array({-0.005}));
}

TEST_CASE_FIXTURE(SessionHarness, "With correct_lever, only the lever on the stimulus side is rewarded") {
    Stage stage = anyLeverStage();
    stage.response.accept = StageResponse::Accept::CorrectLever;
    start(stage);  // The stimulus is on the right, see `kSeed`
    run(100ms);

    SUBCASE("The correct lever") {
        press(Input::RightLever);
        run(100ms);
        press(Input::NosePoke);
        run(10ms);

        REQUIRE(trials().size() == 1);
        json trial = trials()[0];
        CHECK(trial["correctChoice"] == 1);
        CHECK(trial["choice"] == 1);
        CHECK(trial["feedbackType"] == 1);
        CHECK(trial["valveOpen_times"] == 0.110);
    }
    SUBCASE("The other lever") {
        press(Input::LeftLever);
        run(10ms);

        REQUIRE(trials().size() == 1);
        json trial = trials()[0];
        CHECK(trial["correctChoice"] == 1);
        CHECK(trial["choice"] == -1);
        CHECK(trial["response_times"] == 0.100);
        CHECK(trial["feedbackType"] == -1);
        CHECK(trial["valveOpen_times"].is_null());
        CHECK(trial["rewardValveTime"] == 0.0);
    }
}

TEST_CASE_FIXTURE(SessionHarness, "Without a response phase, water is delivered at onset and the lick is the response") {
    start(rewardAtOnsetStage());

    SUBCASE("A lick") {
        run(100ms);
        press(Input::NosePoke);
        run(10ms);

        REQUIRE(trials().size() == 1);
        json trial = trials()[0];
        CHECK(trial["valveOpen_times"] == 0.0);
        CHECK(trial["rewardLick_times"] == 0.100);
        CHECK(trial["response_times"] == 0.100);
        CHECK(trial["choice"] == 0);
        CHECK(trial["feedbackType"] == 1);
        CHECK(trial["feedback_times"] == 0.110);
    }
    SUBCASE("No lick within the retrieval window") {
        run(1000ms);

        REQUIRE(trials().size() == 1);
        json trial = trials()[0];
        CHECK(trial["valveOpen_times"] == 0.0);
        CHECK(trial["rewardLick_times"].is_null());
        CHECK(trial["response_times"].is_null());
        CHECK(trial["feedbackType"] == -1);
        CHECK(trial["feedback_times"] == 1.0);
    }
}

TEST_CASE_FIXTURE(SessionHarness, "The trial completes once the water valve has closed") {
    Stage stage = rewardAtOnsetStage();
    stage.reward.valveTimeMs = 100;
    start(stage);
    run(20ms);
    press(Input::NosePoke);  // Accepted at 30 ms, the valve is open until 100 ms
    run(10ms);
    CHECK(trials().empty());

    run(70ms);
    REQUIRE(trials().size() == 1);
    json trial = trials()[0];
    CHECK(trial["rewardLick_times"] == 0.020);
    CHECK(trial["intervals_1"] == 0.100);
}

TEST_CASE_FIXTURE(SessionHarness, "An error starts the error timeout, with the lights off") {
    Stage stage = anyLeverStage();
    stage.response.outputs.leverLights = true;
    stage.errorTimeout = {true, 1000};
    start(stage);
    CHECK(gpio.state(Output::LeftLeverLight));

    run(500ms);
    CHECK_FALSE(gpio.state(Output::LeftLeverLight));
    CHECK_FALSE(gpio.state(Output::RightLeverLight));
    run(999ms);
    CHECK(trials().empty());

    run(1ms);
    REQUIRE(trials().size() == 1);
    json trial = trials()[0];
    CHECK(trial["feedbackType"] == -1);
    CHECK(trial["feedback_times"] == 0.500);
    CHECK(trial["intervals_1"] == 1.500);
    json record = messages("trial_record")[0];
    CHECK(record["states"]["response"] == enteredOnce(0.0, 0.500));
    CHECK(record["states"]["error_timeout"] == enteredOnce(0.500, 1.500));
}

TEST_CASE_FIXTURE(SessionHarness, "Each phase switches the lever lights and port light to its settings") {
    Stage stage = anyLeverStage();
    stage.response.outputs = {true, false};
    stage.reward.outputs = {false, true};
    start(stage);

    CHECK(gpio.state(Output::LeftLeverLight));
    CHECK(gpio.state(Output::RightLeverLight));
    CHECK_FALSE(gpio.state(Output::NoseLight));

    run(100ms);
    press(Input::RightLever);  // Reward retrieval from 110 ms
    run(10ms);
    CHECK_FALSE(gpio.state(Output::LeftLeverLight));
    CHECK_FALSE(gpio.state(Output::RightLeverLight));
    CHECK(gpio.state(Output::NoseLight));

    run(90ms);
    press(Input::NosePoke);  // The trial ends at 210 ms
    run(10ms);
    REQUIRE(trials().size() == 1);
    CHECK_FALSE(gpio.state(Output::LeftLeverLight));
    CHECK_FALSE(gpio.state(Output::RightLeverLight));
    CHECK_FALSE(gpio.state(Output::NoseLight));
}

TEST_CASE_FIXTURE(SessionHarness, "The stimulus is shown at onset on one display, the other blank") {
    Stage stage = anyLeverStage();

    SUBCASE("Vertical only: vertical bars on the stimulus display") {
        start(stage);
        run(500ms);

        REQUIRE(trials().size() == 1);
        json trial = trials()[0];
        CHECK(trial["stimSide"] == "right");
        CHECK(trial["stimOnTrigger_times"] == 0.0);
        CHECK(trial["contrastLeft"].is_null());
        CHECK(trial["contrastRight"] == 1.0);
        CHECK(trial["correctChoice"].is_null());
    }
    SUBCASE("Vertical and horizontal: grating on the stimulus display, the other blank") {
        stage.stimulus = StageStimulus::VerticalAndHorizontal;
        stage.response.accept = StageResponse::Accept::CorrectLever;
        start(stage);
        run(500ms);

        REQUIRE(trials().size() == 1);
        json trial = trials()[0];
        // kSeed: 1st flip (even → false) → right display; 2nd flip (even → false) → vertical, not horizontal.
        // Vertical on the right → correct lever is right (same side, +1).
        CHECK(trial["stimSide"] == "right");
        CHECK(trial["contrastRight"] == 1.0);
        CHECK(trial["contrastLeft"].is_null());
        CHECK(trial["correctChoice"] == 1);
    }
}

TEST_CASE_FIXTURE(SessionHarness, "The stimulus clears at the response unless keep_stimulus is set") {
    Stage stage = anyLeverStage();
    double clearedAt = 0.0;
    SUBCASE("Cleared at the response") {
        clearedAt = 0.110;
    }
    SUBCASE("Kept until reward retrieval ends") {
        stage.reward.keepStimulus = true;
        clearedAt = 0.210;
    }

    start(stage);
    run(100ms);
    press(Input::LeftLever);  // Accepted at 110 ms
    run(100ms);
    press(Input::NosePoke);  // Accepted at 210 ms, ending the trial
    run(10ms);

    REQUIRE(trials().size() == 1);
    CHECK(trials()[0]["stimOffTrigger_times"] == clearedAt);
}

TEST_CASE("Bias correction requires the other lever only when one lever was pressed at least max_presses times") {
    const StageBiasCorrection correction{true, 2};
    CHECK(biasCorrection(correction, 1, 0) == std::nullopt);
    CHECK(biasCorrection(correction, 2, 0) == Choice::Right);
    CHECK(biasCorrection(correction, 0, 2) == Choice::Left);
    CHECK(biasCorrection(correction, 2, 1) == Choice::Right);
    CHECK(biasCorrection(correction, 2, 2) == std::nullopt);
    CHECK(biasCorrection(correction, 3, 2) == std::nullopt);
    CHECK(biasCorrection({false, 2}, 2, 0) == std::nullopt);
}

TEST_CASE_FIXTURE(SessionHarness, "After max_presses or more presses of one lever, the next trial rewards only the other") {
    // A press accepted 10 ms after its edge, released 20 ms later
    const auto tap = [this](Input input) {
        press(input);
        run(20ms);
        release(input);
        run(20ms);
    };

    start(biasCorrectionStage());
    run(100ms);
    tap(Input::LeftLever);  // Accepted at 110 ms, the response
    tap(Input::LeftLever);  // During reward retrieval
    tap(Input::LeftLever);
    tap(Input::NosePoke);  // Accepted at 230 ms, ending trial 0. The interval runs until 330 ms.
    run(80ms);             // Trial 2 starts at 330 ms

    SUBCASE("The same lever is an error") {
        tap(Input::LeftLever);

        REQUIRE(trials().size() == 3);
        CHECK(trials()[0]["leftLeverPresses"] == 3);
        CHECK(trials()[0]["correctChoice"].is_null());
        json trial = trials()[2];
        CHECK(trial["correctChoice"] == 1);
        CHECK(trial["choice"] == -1);
        CHECK(trial["feedbackType"] == -1);
        CHECK(trial["rewardValveTime"] == 0.0);
    }
    SUBCASE("The other lever is rewarded, and only that trial is corrected") {
        tap(Input::RightLever);  // Accepted at 350 ms
        tap(Input::NosePoke);    // Ends trial 2 at 400 ms, when the valve closes. The interval runs until 500 ms.
        run(100ms);
        tap(Input::LeftLever);  // Trial 4
        tap(Input::NosePoke);

        REQUIRE(trials().size() == 5);
        CHECK(trials()[2]["correctChoice"] == 1);
        CHECK(trials()[2]["choice"] == 1);
        CHECK(trials()[2]["feedbackType"] == 1);
        CHECK(trials()[4]["correctChoice"].is_null());
        CHECK(trials()[4]["choice"] == -1);
        CHECK(trials()[4]["feedbackType"] == 1);
    }
}

TEST_CASE_FIXTURE(SessionHarness, "Lever presses during the interval count toward bias correction") {
    const auto tap = [this](Input input) {
        press(input);
        run(20ms);
        release(input);
        run(20ms);
    };

    Stage stage = biasCorrectionStage();
    stage.interTrialIntervalMs = 200;
    start(stage);
    run(100ms);
    tap(Input::LeftLever);  // Accepted at 110 ms, water until 160 ms
    tap(Input::NosePoke);   // Ends trial 0 at 160 ms. The interval runs until 360 ms.
    tap(Input::LeftLever);  // During the interval
    tap(Input::LeftLever);
    run(110ms);             // Trial 2 starts at 360 ms
    tap(Input::LeftLever);

    REQUIRE(trials().size() == 3);
    CHECK(trials()[0]["leftLeverPresses"] == 1);
    CHECK(trials()[1]["leftLeverPresses"] == 2);
    CHECK(trials()[2]["correctChoice"] == 1);
    CHECK(trials()[2]["feedbackType"] == -1);
}
