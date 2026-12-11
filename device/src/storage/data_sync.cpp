#include "storage/data_sync.h"

#include <set>
#include <utility>

#include <spdlog/spdlog.h>

DataSync::DataSync(const Storage& storage, Sender send) : storage_(storage), send_(std::move(send)) {}

void DataSync::start(const std::vector<std::string>& exclude, const std::string& activeSession) {
    if (active_) {
        spdlog::warn("[Storage] Restarting the data sync, {} file(s) were not sent", pending_.size());
    }

    // Files of a session being recorded are left for a later sync
    if (!activeSession.empty()) {
        spdlog::warn("[Storage] Skipping {} until its session ends", activeSession);
    }

    const std::set<std::string> existing(exclude.begin(), exclude.end());
    const std::string activePrefix = activeSession + "/";
    pending_.clear();
    for (std::string& name : storage_.list()) {
        if (existing.count(name) || (!activeSession.empty() && name.rfind(activePrefix, 0) == 0)) {
            continue;
        }
        pending_.push_back(std::move(name));
    }

    // Lets the dashboard show the sync's progress. A file that can't be read is listed but not sent.
    send_({{"type", "data_sync_started"},
           {"files", std::vector<std::string>(pending_.begin(), pending_.end())},
           {"skipped_session", activeSession}});

    sent_ = 0;
    active_ = true;
}

void DataSync::update() {
    if (!active_) {
        return;
    }

    if (!pending_.empty()) {
        const std::string name = std::move(pending_.front());
        pending_.pop_front();
        // A file that can't be read is logged by `Storage` and skipped
        if (const auto contents = storage_.read(name)) {
            // Invalid UTF-8 in the contents is replaced when the message is serialized, see `DeviceServer::broadcast()`
            send_({{"type", "data_file"}, {"name", name}, {"contents", *contents}});
            sent_++;
        }
    }

    if (pending_.empty()) {
        spdlog::info("[Storage] Data sync sent {} file(s)", sent_);
        send_({{"type", "data_sync_complete"}});
        active_ = false;
    }
}
