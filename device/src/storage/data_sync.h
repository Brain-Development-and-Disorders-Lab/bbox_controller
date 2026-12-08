#pragma once

#include <cstddef>
#include <deque>
#include <functional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "storage/storage.h"

// Sends stored files to the dashboard in reply to `data_sync`: a `data_file` message per file, then
// `data_sync_complete`. Files are sent a few at a time from the main loop, so a large sync does not stall input
// handling, the session, or rendering.
class DataSync {
public:
    using Sender = std::function<void(const nlohmann::json& message)>;

    /// Most file bytes read and sent per `update()`. At least one file is always sent, however large.
    static constexpr size_t kBytesPerUpdate = 256 * 1024;

    DataSync(const Storage& storage, Sender send);

    /// Starts sending every stored file not named in `exclude`, replacing any sync in progress
    /// @param exclude Files the dashboard already has, named as by `Storage::list()`
    /// @param activeSession Folder of the session being recorded, as `SessionRunner::activeSessionPath()`, whose files
    /// are left for a later sync. Empty if none.
    void start(const std::vector<std::string>& exclude, const std::string& activeSession);

    /// Sends the next files, and `data_sync_complete` after the last. Call once per frame.
    void update();

    /// True from `start()` until `data_sync_complete` has been sent
    bool active() const { return active_; }

private:
    const Storage& storage_;
    Sender send_;
    std::deque<std::string> pending_;
    int sent_ = 0;
    bool active_ = false;
};
