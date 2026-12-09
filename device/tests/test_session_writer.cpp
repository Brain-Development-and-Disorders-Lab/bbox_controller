#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <signal.h>
#include <sys/resource.h>
#include <unistd.h>

#include <doctest/doctest.h>
#include <nlohmann/json.hpp>

#include "session/session_writer.h"

namespace {
    namespace fs = std::filesystem;

    // A fresh data root in the system's temporary folder, deleted afterwards
    struct TemporaryRoot {
        fs::path path = fs::temp_directory_path() / ("bbox_session_writer_tests_" + std::to_string(::getpid()));

        TemporaryRoot() { fs::remove_all(path); }
        ~TemporaryRoot() { fs::remove_all(path); }
    };

    std::vector<std::string> lines(const fs::path& file) {
        std::ifstream stream(file);
        std::vector<std::string> result;
        for (std::string line; std::getline(stream, line);) {
            result.push_back(line);
        }
        return result;
    }

    nlohmann::json readJson(const fs::path& file) {
        std::ifstream stream(file);
        return nlohmann::json::parse(stream);
    }

    Protocol protocol() {
        Protocol protocol;
        protocol.name = "Test protocol";
        protocol.parameters.water_reward_ms = 100;
        protocol.source = {{"format", "bbox-protocol"}, {"metadata", {{"name", "Test protocol"}}}};
        return protocol;
    }

    TrialRecord rewardedTrial() {
        TrialRecord record;
        record.trialNum = 0;
        record.itemId = "stage_1_1";
        record.stage = 1;
        record.startTime = 1.0;
        record.endTime = 4.5;
        record.goCueTime = 2.0;
        record.responseTime = 2.25;
        record.feedbackTime = 2.25;
        record.choice = Choice::Left;
        record.feedbackType = Feedback::Reward;
        record.rewardValveTime = 0.1;
        record.leftLeverPresses = 1;
        record.stimOnTriggerTime = 1.9;
        record.contrastLeft = 1.0;
        record.cueSide = "left";
        record.cueHemisphere = "same";
        record.correctChoice = Choice::Left;
        record.valveOpenTime = 2.3;
        record.rewardLickTime = 3.0;
        record.nosePokes = 2;
        record.lickTimes = {0.5, 3.0};
        record.states = {{"iti", {0.0, 1.0}}, {"response", {1.0, 1.25}}};
        return record;
    }

    TrialRecord interval() {
        TrialRecord record;
        record.trialNum = 1;
        record.itemId = "interval_1";
        record.type = TrialType::Interval;
        record.startTime = 4.5;
        record.endTime = 6.5;
        return record;
    }
}

TEST_CASE("SessionWriter records a session in numbered folders") {
    TemporaryRoot root;
    SessionWriter writer;

    REQUIRE(writer.open(root.path, "M/001", protocol(), nullptr));
    CHECK(writer.active());

    // Unsafe characters in the subject are replaced
    const std::string& path = writer.sessionPath();
    CHECK(path.rfind("Subjects/M_001/", 0) == 0);
    CHECK(path.substr(path.size() - 4) == "/001");
    writer.close(SessionState::Completed, {});

    SessionWriter second;
    REQUIRE(second.open(root.path, "M/001", protocol(), nullptr));
    CHECK(second.sessionPath().substr(second.sessionPath().size() - 4) == "/002");
    second.close(SessionState::Completed, {});
}

TEST_CASE("SessionWriter writes each trial to the trials table and task data") {
    TemporaryRoot root;
    SessionWriter writer;
    REQUIRE(writer.open(root.path, "M001", protocol(), nullptr));
    const fs::path session = root.path / writer.sessionPath();

    writer.writeTrial(rewardedTrial());
    writer.writeTrial(interval());

    SUBCASE("Trials table") {
        const auto table = lines(session / "alf/_ibl_trials.table.csv");
        REQUIRE(table.size() == 3);
        CHECK(table[0] ==
              "intervals_0,intervals_1,stimOnTrigger_times,stimOn_times,stimOffTrigger_times,stimOff_times,goCue_times,"
              "response_times,choice,feedback_times,feedbackType,rewardVolume,contrastLeft,contrastRight,trialNum,"
              "timelineItem,itemRepetition,trialType,stage,cueSide,cueHemisphere,correctChoice,valveOpen_times,"
              "rewardLick_times,rewardValveTime,nosePokes,leftLeverPresses,rightLeverPresses,interrupted");
        CHECK(table[1] ==
              "1.000000,4.500000,1.900000,NaN,NaN,NaN,2.000000,2.250000,-1,2.250000,1,NaN,1.000000,NaN,0,"
              "\"stage_1_1\",0,\"training\",1,\"left\",\"same\",-1,2.300000,3.000000,0.100000,2,1,0,0");
        // Intervals have no choice, feedback, stage, or cue
        CHECK(table[2] ==
              "4.500000,6.500000,NaN,NaN,NaN,NaN,NaN,NaN,NaN,NaN,NaN,NaN,NaN,NaN,1,\"interval_1\",0,\"interval\","
              "NaN,NaN,NaN,NaN,NaN,NaN,0.000000,0,0,0,0");
    }

    SUBCASE("Licks table") {
        const auto table = lines(session / "alf/_ibl_licks.table.csv");
        CHECK(table == std::vector<std::string>{"times,trialNum", "0.500000,0", "3.000000,0"});
    }

    SUBCASE("Task data") {
        const auto taskData = lines(session / "raw_task_data_00/_bbox_taskData.raw.jsonable");
        REQUIRE(taskData.size() == 2);

        const auto trial = nlohmann::json::parse(taskData[0]);
        CHECK(trial["response_side"] == -1);
        CHECK(trial["trial_correct"] == true);
        CHECK(trial["response_time"].get<double>() == doctest::Approx(0.25));
        CHECK(trial["behavior_data"]["States timestamps"]["response"] == nlohmann::json{{1.0, 1.25}});
        CHECK(trial["cue_side"] == "left");
        CHECK(trial["cue_hemisphere"] == "same");
        CHECK(trial["correct_choice"] == -1);

        const auto pause = nlohmann::json::parse(taskData[1]);
        CHECK(pause["response_side"].is_null());
        CHECK(pause["trial_correct"].is_null());
        CHECK(pause["stage"].is_null());
        CHECK(pause["cue_side"].is_null());
        CHECK(pause["correct_choice"].is_null());
    }

    writer.close(SessionState::Stopped, {});
}

TEST_CASE("SessionWriter records the end state and totals when closed") {
    TemporaryRoot root;
    SessionWriter writer;
    REQUIRE(writer.open(root.path, "M001", protocol(), nullptr));
    const fs::path settingsFile = root.path / writer.sessionPath() / "raw_task_data_00/_bbox_taskSettings.raw.json";

    const auto initial = readJson(settingsFile);
    CHECK(initial["SESSION_END_STATE"].is_null());
    CHECK(initial["PROTOCOL_NAME"] == "Test protocol");
    CHECK(initial["PARAMETERS"]["water_reward_ms"] == 100);
    CHECK(initial["PARAMETERS"]["reaction_window_ms"] == 0);

    // The protocol file is saved as received
    const fs::path protocolFile = root.path / writer.sessionPath() / "raw_task_data_00/_bbox_taskProtocol.raw.json";
    CHECK(readJson(protocolFile) == protocol().source);

    writer.writeTrial(rewardedTrial());
    Statistics statistics;
    statistics.n_trials = 1;
    statistics.n_correct_trials = 1;
    statistics.n_rewards = 1;
    writer.close(SessionState::Stopped, statistics);
    CHECK_FALSE(writer.active());

    const auto settings = readJson(settingsFile);
    CHECK(settings["SESSION_END_STATE"] == "stopped");
    CHECK(settings["NTRIALS"] == 1);
    CHECK(settings["NTRIALS_CORRECT"] == 1);
    CHECK(settings["NREWARDS"] == 1);
    CHECK(settings["TOTAL_REWARD_VALVE_TIME"].get<double>() == doctest::Approx(0.1));

    // Writes after closing are ignored
    writer.writeTrial(interval());
    CHECK(lines(root.path / writer.sessionPath() / "alf/_ibl_trials.table.csv").size() == 2);
}

TEST_CASE("SessionWriter keeps the last session's path when opening fails") {
    TemporaryRoot root;
    SessionWriter writer;
    REQUIRE(writer.open(root.path, "M001", protocol(), nullptr));
    const std::string first = writer.sessionPath();
    writer.close(SessionState::Completed, {});

    // A file where the subject's folder should be
    const fs::path blocked = root.path / "Subjects" / "M002";
    std::ofstream(blocked) << "";
    CHECK_FALSE(writer.open(root.path, "M002", protocol(), nullptr));
    CHECK_FALSE(writer.active());
    CHECK(writer.sessionPath() == first);
}

TEST_CASE("SessionWriter numbers sessions past folders that are not sessions") {
    TemporaryRoot root;
    SessionWriter writer;
    REQUIRE(writer.open(root.path, "M001", protocol(), nullptr));
    writer.close(SessionState::Completed, {});
    const fs::path dateDirectory = (root.path / writer.sessionPath()).parent_path();

    // Too large for an int, and not a number
    fs::create_directories(dateDirectory / "99999999999999999999");
    fs::create_directories(dateDirectory / "notes");

    REQUIRE(writer.open(root.path, "M001", protocol(), nullptr));
    CHECK(writer.sessionPath().substr(writer.sessionPath().size() - 4) == "/002");
    writer.close(SessionState::Completed, {});
}

TEST_CASE("SessionWriter reports a trial it could not write") {
    TemporaryRoot root;
    SessionWriter writer;
    REQUIRE(writer.open(root.path, "M001", protocol(), nullptr));

    // A file size limit stands in for a full disk: writes past it fail with EFBIG instead of raising SIGXFSZ
    rlimit original{};
    REQUIRE(getrlimit(RLIMIT_FSIZE, &original) == 0);
    const auto previousHandler = signal(SIGXFSZ, SIG_IGN);
    rlimit limited = original;
    limited.rlim_cur = 4096;
    REQUIRE(setrlimit(RLIMIT_FSIZE, &limited) == 0);

    TrialRecord large = rewardedTrial();
    large.stimuli = nlohmann::json::array();
    for (int i = 0; i < 200; i++) {
        large.stimuli.push_back({{"action", "fill"}, {"padding", std::string(64, 'x')}});
    }
    CHECK_THROWS_AS(writer.writeTrial(large), std::runtime_error);

    setrlimit(RLIMIT_FSIZE, &original);
    signal(SIGXFSZ, previousHandler);
    writer.close(SessionState::Stopped, {});
}
