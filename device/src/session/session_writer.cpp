#include "session/session_writer.h"

#include <algorithm>
#include <charconv>
#include <chrono>
#include <ctime>
#include <optional>
#include <stdexcept>

#include <spdlog/fmt/fmt.h>
#include <spdlog/spdlog.h>

#include "logging.h"

namespace {
    constexpr const char* kRawCollection = "raw_task_data_00";
    constexpr const char* kTaskDataFile = "_bbox_taskData.raw.jsonable";
    constexpr const char* kTaskSettingsFile = "_bbox_taskSettings.raw.json";
    constexpr const char* kTaskProtocolFile = "_bbox_taskProtocol.raw.json";
    constexpr const char* kTrialsTableFile = "alf/_ibl_trials.table.csv";
    constexpr const char* kLicksTableFile = "alf/_ibl_licks.table.csv";

    // Local wall-clock time, formatted like iblrig's `datetime.now().isoformat()`
    std::string isoTime(std::chrono::system_clock::time_point time) {
        const std::time_t seconds = std::chrono::system_clock::to_time_t(time);
        std::tm local{};
        localtime_r(&seconds, &local);
        char buffer[32];
        std::strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%S", &local);
        const auto micros =
            std::chrono::duration_cast<std::chrono::microseconds>(time.time_since_epoch()).count() % 1000000;
        return fmt::format("{}.{:06d}", buffer, micros);
    }

    // Subject names are used as folder names. Characters that are unsafe in a path are replaced with `_`.
    std::string safeName(std::string name) {
        for (char& c : name) {
            if (std::string("\\/:*?\"<>|").find(c) != std::string::npos) {
                c = '_';
            }
        }
        return name == "." || name == ".." ? "_" : name;
    }

    // One more than the highest numbered session folder for the day, like iblrig
    int nextSessionNumber(const std::filesystem::path& dateDirectory) {
        int highest = 0;
        std::error_code error;
        for (const auto& entry : std::filesystem::directory_iterator(dateDirectory, error)) {
            const std::string name = entry.path().filename().string();
            // Only folders whose whole name is a positive integer are sessions
            int number = 0;
            const auto [end, parseError] = std::from_chars(name.data(), name.data() + name.size(), number);
            if (entry.is_directory() && parseError == std::errc() && end == name.data() + name.size() && number > 0) {
                highest = std::max(highest, number);
            }
        }
        return highest + 1;
    }

    std::string text(const std::string& value) {
        std::string quoted = "\"";
        for (char c : value) {
            quoted += c == '"' ? "\"\"" : std::string(1, c);
        }
        return quoted + "\"";
    }

    // A CSV cell: times with six decimal places, quoted text, booleans as 1 or 0, and NaN for a missing value
    std::string cell(const nlohmann::ordered_json& value) {
        if (value.is_null()) {
            return "NaN";
        }
        if (value.is_boolean()) {
            return value.get<bool>() ? "1" : "0";
        }
        if (value.is_string()) {
            return text(value.get<std::string>());
        }
        if (value.is_number_float()) {
            return fmt::format("{:.6f}", value.get<double>());
        }
        return value.dump();
    }

    std::string csvLine(const nlohmann::ordered_json& row, bool header) {
        std::string line;
        for (const auto& [column, value] : row.items()) {
            line += (line.empty() ? "" : ",") + (header ? column : cell(value));
        }
        return line;
    }

    template <class T>
    nlohmann::json optionalJson(const std::optional<T>& value) {
        return value ? nlohmann::json(*value) : nlohmann::json(nullptr);
    }
}

nlohmann::ordered_json trialsTableRow(const TrialRecord& record) {
    // IBL's trials columns first, then the device's own
    return {
        {"intervals_0", record.startTime},
        {"intervals_1", record.endTime},
        {"stimOnTrigger_times", optionalJson(record.stimOnTriggerTime)},
        {"stimOn_times", optionalJson(record.stimOnTime)},
        {"stimOffTrigger_times", optionalJson(record.stimOffTriggerTime)},
        {"stimOff_times", optionalJson(record.stimOffTime)},
        {"goCue_times", optionalJson(record.goCueTime)},
        {"response_times", optionalJson(record.responseTime)},
        {"choice", optionalJson(iblCode(record.choice))},
        {"feedback_times", optionalJson(record.feedbackTime)},
        {"feedbackType", optionalJson(iblCode(record.feedbackType))},
        {"rewardVolume", optionalJson(record.rewardVolume)},
        {"contrastLeft", optionalJson(record.contrastLeft)},
        {"contrastRight", optionalJson(record.contrastRight)},
        {"trialNum", record.trialNum},
        {"timelineItem", record.itemId},
        {"itemRepetition", record.itemRepetition},
        {"trialType", trialTypeName(record.type)},
        {"stage", optionalJson(record.stage)},
        {"cueSide", optionalJson(record.cueSide)},
        {"cueHemisphere", optionalJson(record.cueHemisphere)},
        {"correctChoice", optionalJson(iblCode(record.correctChoice))},
        {"valveOpen_times", optionalJson(record.valveOpenTime)},
        {"rewardLick_times", optionalJson(record.rewardLickTime)},
        {"rewardValveTime", record.rewardValveTime},
        {"nosePokes", record.nosePokes},
        {"leftLeverPresses", record.leftLeverPresses},
        {"rightLeverPresses", record.rightLeverPresses},
        {"interrupted", record.interrupted},
    };
}

bool SessionWriter::open(const std::filesystem::path& root, const std::string& subject, const Protocol& protocol,
                         const nlohmann::json& display) {
    const auto now = std::chrono::system_clock::now();
    const std::string startTime = isoTime(now);
    const std::string date = startTime.substr(0, 10);

    const auto dateDirectory = root / "Subjects" / safeName(subject) / date;
    const int sessionNumber = nextSessionNumber(dateDirectory);
    const std::string sessionFolder = fmt::format("{:03d}", sessionNumber);
    directory_ = dateDirectory / sessionFolder;

    // Each folder's error is checked separately. A later success clears the error code.
    for (const auto& folder : {directory_ / kRawCollection, directory_ / "alf"}) {
        std::error_code error;
        std::filesystem::create_directories(folder, error);
        if (error) {
            spdlog::error("[Storage] Unable to create {}: {}", folder.string(), error.message());
            return false;
        }
    }

    // Closed before checking. A write error can appear when the buffer is flushed.
    std::ofstream protocolFile(directory_ / kRawCollection / kTaskProtocolFile);
    protocolFile << protocol.source.dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
    protocolFile.close();

    taskData_.open(directory_ / kRawCollection / kTaskDataFile);
    trialsTable_.open(directory_ / kTrialsTableFile);
    trialsTable_ << csvLine(trialsTableRow({}), true) << std::endl;
    licksTable_.open(directory_ / kLicksTableFile);
    licksTable_ << "times,trialNum" << std::endl;
    if (!protocolFile || !taskData_ || !trialsTable_ || !licksTable_) {
        spdlog::error("[Storage] Unable to write session files in {}", directory_.string());
        taskData_.close();
        trialsTable_.close();
        licksTable_.close();
        return false;
    }

    rewardValveTime_ = 0.0;
    settings_ = {
        {"SUBJECT_NAME", subject},
        {"SESSION_DATE", date},
        {"SESSION_NUMBER", sessionNumber},
        {"SESSION_START_TIME", startTime},
        {"SESSION_END_TIME", nullptr},
        {"SESSION_END_STATE", nullptr},
        {"PROTOCOL_NAME", protocol.name},
        {"PROTOCOL_LOOP", protocol.loop},
        {"SESSION_DURATION_MIN", protocol.sessionDurationMin},
        {"PARAMETERS", protocol.parameters},
        {"DISPLAY", display},
        {"NTRIALS", 0},
        {"NTRIALS_CORRECT", 0},
        {"NREWARDS", 0},
        {"TOTAL_REWARD_VALVE_TIME", 0.0},
        {"TOTAL_WATER_DELIVERED", nullptr},  // uL, unknown until the water valve is calibrated
        {"TIMEBASE", "Seconds from SESSION_START_TIME, measured with the device's monotonic clock"},
    };
    if (!writeSettings()) {
        taskData_.close();
        trialsTable_.close();
        licksTable_.close();
        return false;
    }

    active_ = true;
    sessionPath_ = "Subjects/" + safeName(subject) + "/" + date + "/" + sessionFolder;
    spdlog::info("[Storage] Recording session to {}", directory_.string());
    return true;
}

void SessionWriter::writeTrial(const TrialRecord& record) {
    if (!active_) {
        return;
    }

    // As in Bpod, each state is a list of [start, end] pairs, one per entry into the state
    nlohmann::json states = nlohmann::json::object();
    for (const auto& [state, interval] : record.states) {
        states[state].push_back({interval[0], interval[1]});
    }

    std::optional<double> reactionTime;
    if (record.responseTime && record.goCueTime) {
        reactionTime = *record.responseTime - *record.goCueTime;
    }

    const nlohmann::json line = {
        {"trial_num", record.trialNum},
        {"timeline_item", record.itemId},
        {"item_repetition", record.itemRepetition},
        {"trial_type", trialTypeName(record.type)},
        {"stage", optionalJson(record.stage)},
        {"parameters", record.parameters},
        {"cue_side", optionalJson(record.cueSide)},
        {"cue_hemisphere", optionalJson(record.cueHemisphere)},
        {"correct_choice", optionalJson(iblCode(record.correctChoice))},
        {"response_side", optionalJson(iblCode(record.choice))},
        {"response_time", optionalJson(reactionTime)},
        {"trial_correct", record.feedbackType ? nlohmann::json(*record.feedbackType == Feedback::Reward)
                                              : nlohmann::json(nullptr)},
        {"reward_valve_time", record.rewardValveTime},
        {"interrupted", record.interrupted},
        {"reward_amount", optionalJson(record.rewardVolume)},
        {"behavior_data",
         {
             {"Trial start timestamp", record.startTime},
             {"Trial end timestamp", record.endTime},
             {"States timestamps", states},
             {"Events timestamps", record.events},
             {"Stimuli", record.stimuli},
         }},
    };
    // Invalid UTF-8, e.g. in a file name, is replaced and does not throw
    taskData_ << line.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace) << std::endl;

    trialsTable_ << csvLine(trialsTableRow(record), false) << std::endl;
    for (const double time : record.lickTimes) {
        licksTable_ << fmt::format("{:.6f},{}", time, record.trialNum) << std::endl;
    }

    rewardValveTime_ += record.rewardValveTime;

    // Streams do not throw. A full disk or I/O error is detected here. A failed stream stays failed.
    if (!taskData_ || !trialsTable_ || !licksTable_) {
        throw std::runtime_error("unable to write to " + directory_.string());
    }
}

void SessionWriter::close(SessionState state, const Statistics& statistics) {
    if (!active_) {
        return;
    }
    // Set first. The writer is inactive even if a step below fails.
    active_ = false;
    settings_["SESSION_END_TIME"] = isoTime(std::chrono::system_clock::now());
    settings_["SESSION_END_STATE"] = sessionStateName(state);
    settings_["NTRIALS"] = statistics.n_trials;
    settings_["NTRIALS_CORRECT"] = statistics.n_correct_trials;
    settings_["NREWARDS"] = statistics.n_rewards;
    settings_["TOTAL_REWARD_VALVE_TIME"] = rewardValveTime_;
    const bool saved = writeSettings();

    taskData_.close();
    trialsTable_.close();
    licksTable_.close();
    if (saved && taskData_ && trialsTable_ && licksTable_) {
        logSuccess("[Storage] Session saved to {}", directory_.string());
    } else {
        spdlog::error("[Storage] Session in {} was not saved completely", directory_.string());
    }
}

bool SessionWriter::writeSettings() {
    const auto path = directory_ / kRawCollection / kTaskSettingsFile;
    std::ofstream file(path);
    file << settings_.dump(4, ' ', false, nlohmann::json::error_handler_t::replace);
    // Closed before checking. A write error can appear when the buffer is flushed.
    file.close();
    if (!file) {
        spdlog::error("[Storage] Unable to write {}", path.string());
        return false;
    }
    return true;
}
