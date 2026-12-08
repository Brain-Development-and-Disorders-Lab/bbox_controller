#include "storage/data_sync.h"

#include <set>
#include <utility>

#include <spdlog/spdlog.h>

DataSync::DataSync(const Storage& storage, Sender send) : storage_(storage), send_(std::move(send)) {}

void DataSync::start(const std::vector<std::string>& exclude, const std::string& activeSession) {
    if (active_) {
        spdlog::warn("[Storage] Restarting the data sync, {} file(s) were not sent", pending_.size());
    }

    // Files of a session still being recorded are left for the next sync, since the dashboard never overwrites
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

    sent_ = 0;
    active_ = true;
}

void DataSync::update() {
    if (!active_) {
        return;
    }

    size_t bytes = 0;
    while (!pending_.empty() && bytes < kBytesPerUpdate) {
        const std::string name = std::move(pending_.front());
        pending_.pop_front();

        const auto contents = storage_.read(name);
        if (!contents) {
            continue;
        }
        bytes += contents->size();
        try {
            send_({{"type", "data_file"}, {"name", name}, {"contents", *contents}});
            sent_++;
        } catch (const nlohmann::json::exception& error) {
            spdlog::error("[Storage] Unable to send {}: {}", name, error.what());
        }
    }

    if (pending_.empty()) {
        spdlog::info("[Storage] Data sync sent {} file(s)", sent_);
        send_({{"type", "data_sync_complete"}});
        active_ = false;
    }
}
