#pragma once

#include <filesystem>
#include <fstream>
#include <string>

#include <nlohmann/json.hpp>

#include "session/protocol.h"
#include "session/session_data.h"

/// The trial's row of the trials table, keyed by column in column order. Missing values are null. Used for the CSV
/// row, the CSV header, and the `trial_record` message.
nlohmann::ordered_json trialsTableRow(const TrialRecord& record);

/// The trial's `States timestamps`: an object keyed by state name, each a list of [start, end] pairs in seconds from
/// trial start, one per entry into the state. Used for the task data file and the `trial_record` message.
nlohmann::json statesTimestamps(const TrialRecord& record);

// Writes a session's data following IBL's iblrig and ALF conventions, under
// `<root>/Subjects/<subject>/<yyyy-mm-dd>/<NNN>/`:
//
// - `raw_task_data_00/_bbox_taskData.raw.jsonable`, one JSON object per trial, like iblrig's taskData
// - `raw_task_data_00/_bbox_taskSettings.raw.json`, session settings and totals, like iblrig's taskSettings
// - `raw_task_data_00/_bbox_taskProtocol.raw.json`, the protocol file as it was sent
// - `alf/_ibl_trials.table.csv`, one row per trial using IBL's trials columns, times in seconds from session start
// - `alf/_ibl_licks.table.csv`, one row per lick with its time and trial number
//
// Each trial is written and flushed to the operating system as soon as it finishes. A process crash loses at most the
// trial in progress. A power loss can lose more.
class SessionWriter {
public:
    /// Creates the next numbered session folder for today and writes the initial files, including `protocol.source`
    /// @param display The display settings and patch sizes, recorded as `DISPLAY` in the task settings
    /// @param dashboard Recorded as `DASHBOARD_VERSION` and `DASHBOARD_COMMIT` in the task settings
    /// @return False if any file can't be written
    bool open(const std::filesystem::path& root, const std::string& subject, const Protocol& protocol,
              const nlohmann::json& display, const SoftwareBuild& dashboard);
    /// Appends a trial to the task data, trials table, and licks table, flushed immediately
    /// @throws std::runtime_error if any file could not be written, e.g. the disk is full
    void writeTrial(const TrialRecord& record);
    /// Records the end time, final state, and totals, then closes the files
    /// @param state `Completed` or `Stopped`
    void close(SessionState state, const Statistics& statistics);

    bool active() const { return active_; }
    /// The last session opened, relative to the data root, e.g. "Subjects/M001/2026-10-20/001". Kept after `close()`
    /// and after a failed `open()`.
    const std::string& sessionPath() const { return sessionPath_; }

private:
    /// Rewrites the task settings file from `settings_`
    /// @return False if it could not be written, the reason is logged
    bool writeSettings();
    /// Closes the task data, trials table, and licks table. A stream that failed stays failed.
    void closeFiles();

    bool active_ = false;
    std::filesystem::path directory_;
    std::string sessionPath_;
    nlohmann::json settings_;
    double rewardValveTime_ = 0.0;
    std::ofstream taskData_;
    std::ofstream trialsTable_;
    std::ofstream licksTable_;
};
