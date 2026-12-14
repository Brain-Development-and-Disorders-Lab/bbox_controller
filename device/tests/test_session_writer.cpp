// The session files, see docs/session-data.md

#include <filesystem>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "session/session_writer.h"
#include "support/files.h"
#include "version.h"

using nlohmann::json;

namespace {
    const std::filesystem::path kTrialsTable = "alf/_ibl_trials.table.csv";
    const std::filesystem::path kLicksTable = "alf/_ibl_licks.table.csv";
    const std::filesystem::path kTaskData = "raw_task_data_00/_bbox_taskData.raw.jsonable";
    const std::filesystem::path kTaskSettings = "raw_task_data_00/_bbox_taskSettings.raw.json";
    const std::filesystem::path kTaskProtocol = "raw_task_data_00/_bbox_taskProtocol.raw.json";

    const SoftwareBuild kDashboard{"1.4.0", "0123456789abcdef0123456789abcdef01234567"};

    Protocol testProtocol() {
        Protocol protocol;
        protocol.name = "Test";
        protocol.sessionDurationMin = 30;
        protocol.source = {{"format", "bbox-protocol"}};
        return protocol;
    }

    // A rewarded training trial, 1 s to 2.5 s after the session start
    TrialRecord rewardedTrial() {
        TrialRecord record;
        record.trialNum = 3;
        record.startTime = 1.0;
        record.endTime = 2.5;
        record.goCueTime = 1.0;
        record.responseTime = 1.25;
        record.choice = Choice::Right;
        record.feedbackTime = 1.26;
        record.feedbackType = Feedback::Reward;
        record.stimSide = "right";
        record.correctChoice = Choice::Right;
        record.rewardValveTime = 0.05;
        record.nosePokes = 2;
        record.lickTimes = {1.5, 1.75};
        return record;
    }

    /// The rows of a CSV file keyed by column. Cells are split at commas: the values tested contain none.
    std::vector<std::map<std::string, std::string>> readTable(const std::filesystem::path& path) {
        const std::vector<std::string> lines = readLines(path);
        const auto split = [](const std::string& line) {
            std::vector<std::string> cells;
            std::istringstream stream(line);
            for (std::string cell; std::getline(stream, cell, ',');) {
                cells.push_back(cell);
            }
            return cells;
        };

        REQUIRE_FALSE(lines.empty());
        const std::vector<std::string> columns = split(lines[0]);
        std::vector<std::map<std::string, std::string>> rows;
        for (size_t i = 1; i < lines.size(); i++) {
            const std::vector<std::string> cells = split(lines[i]);
            REQUIRE(cells.size() == columns.size());
            std::map<std::string, std::string> row;
            for (size_t j = 0; j < columns.size(); j++) {
                row[columns[j]] = cells[j];
            }
            rows.push_back(row);
        }
        return rows;
    }
}

TEST_CASE("Sessions are numbered per subject and day, with unsafe characters in the subject replaced") {
    TempDir root;
    SessionWriter writer;

    REQUIRE(writer.open(root.path(), "M/1", testProtocol(), json::object(), kDashboard));
    const std::filesystem::path first = writer.sessionPath();
    writer.close(SessionState::Completed, {});
    REQUIRE(writer.open(root.path(), "M/1", testProtocol(), json::object(), kDashboard));
    const std::filesystem::path second = writer.sessionPath();
    writer.close(SessionState::Completed, {});

    CHECK(first.filename() == "001");
    CHECK(second.filename() == "002");
    CHECK(first.parent_path().parent_path() == "Subjects/M_1");
    CHECK(json::parse(readFile(root.path() / first / kTaskProtocol)) == testProtocol().source);
}

TEST_CASE("A trial is appended to the trials table, licks table, and task data") {
    TempDir root;
    SessionWriter writer;
    REQUIRE(writer.open(root.path(), "M001", testProtocol(), json::object(), kDashboard));
    writer.writeTrial(rewardedTrial());
    const std::filesystem::path folder = root.path() / writer.sessionPath();

    // Times with six decimal places, quoted text, booleans as 0 or 1, and NaN for missing values
    const auto rows = readTable(folder / kTrialsTable);
    REQUIRE(rows.size() == 1);
    std::map<std::string, std::string> row = rows[0];
    CHECK(row["intervals_0"] == "1.000000");
    CHECK(row["intervals_1"] == "2.500000");
    CHECK(row["response_times"] == "1.250000");
    CHECK(row["choice"] == "1");
    CHECK(row["feedbackType"] == "1");
    CHECK(row["stimOn_times"] == "NaN");
    CHECK(row["rewardVolume"] == "NaN");
    CHECK(row["trialNum"] == "3");
    CHECK(row["trialType"] == "\"training\"");
    CHECK(row["stimSide"] == "\"right\"");
    CHECK(row["correctChoice"] == "1");
    CHECK(row["nosePokes"] == "2");
    CHECK(row["interrupted"] == "0");

    CHECK(readLines(folder / kLicksTable) == std::vector<std::string>{"times,trialNum", "1.500000,3", "1.750000,3"});

    const std::vector<std::string> lines = readLines(folder / kTaskData);
    REQUIRE(lines.size() == 1);
    json data = json::parse(lines[0]);
    CHECK(data["trial_num"] == 3);
    CHECK(data["response_side"] == 1);
    CHECK(data["response_time"] == doctest::Approx(0.25));
    CHECK(data["trial_correct"] == true);
    CHECK(data["reward_amount"].is_null());
}

TEST_CASE("The task settings record the end state and totals when the session closes") {
    TempDir root;
    SessionWriter writer;
    REQUIRE(writer.open(root.path(), "M001", testProtocol(), json::object(), kDashboard));
    const std::filesystem::path settingsFile = root.path() / writer.sessionPath() / kTaskSettings;

    json settings = json::parse(readFile(settingsFile));
    CHECK(settings["SUBJECT_NAME"] == "M001");
    CHECK(settings["PROTOCOL_NAME"] == "Test");
    CHECK(settings["SESSION_END_STATE"].is_null());
    CHECK(settings["DEVICE_VERSION"] == kDeviceVersion);
    CHECK(settings["DEVICE_COMMIT"] == kDeviceCommit);
    CHECK(settings["DASHBOARD_VERSION"] == "1.4.0");
    CHECK(settings["DASHBOARD_COMMIT"] == "0123456789abcdef0123456789abcdef01234567");

    writer.writeTrial(rewardedTrial());
    writer.writeTrial(rewardedTrial());
    writer.close(SessionState::Stopped, Statistics{2, 1, 2});

    settings = json::parse(readFile(settingsFile));
    CHECK(settings["SESSION_END_STATE"] == "stopped");
    CHECK(settings["SESSION_END_TIME"].is_string());
    CHECK(settings["NTRIALS"] == 2);
    CHECK(settings["NTRIALS_CORRECT"] == 1);
    CHECK(settings["NREWARDS"] == 2);
    CHECK(settings["TOTAL_REWARD_VALVE_TIME"] == doctest::Approx(0.1));
}
