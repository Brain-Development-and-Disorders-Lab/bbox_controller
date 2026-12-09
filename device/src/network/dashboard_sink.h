#pragma once

#include <chrono>
#include <deque>
#include <mutex>
#include <set>
#include <string>

#include <ixwebsocket/IXWebSocket.h>
#include <nlohmann/json.hpp>
#include <spdlog/sinks/base_sink.h>

#include "logging.h"

// spdlog sink that forwards log messages to connected dashboards as JSON messages:
//   { "type": "log", "level": "info", "timestamp": <ms since epoch>, "message": "..." }
// Recent messages are kept and replayed to each dashboard when it connects
class DashboardSink final : public spdlog::sinks::base_sink<std::mutex> {
public:
    /// @param historySize Number of recent messages replayed to each new dashboard
    explicit DashboardSink(size_t historySize) : historySize_(historySize) {}

    /// Replays the history to `client`, then starts forwarding live messages to it
    void addClient(ix::WebSocket& client) {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const std::string& payload : history_) {
            client.sendUtf8Text(payload);
        }
        clients_.insert(&client);
    }

    /// Stops forwarding messages to `client`, call before it is destroyed
    void removeClient(ix::WebSocket& client) {
        std::lock_guard<std::mutex> lock(mutex_);
        clients_.erase(&client);
    }

protected:
    void sink_it_(const spdlog::details::log_msg& msg) override {
        const auto timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(msg.time.time_since_epoch());
        const auto levelName = spdlog::level::to_string_view(msg.level);
        const std::string level = msg.logger_name == kSuccessLoggerName ? "success" : std::string(levelName.data(), levelName.size());
        const nlohmann::json record = {
            {"type", "log"},
            {"level", level},
            {"timestamp", timestamp.count()},
            {"message", std::string(msg.payload.data(), msg.payload.size())},
        };

        // Invalid UTF-8 is replaced. Serializing does not throw inside the logger.
        std::string payload = record.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);

        for (ix::WebSocket* client : clients_) {
            client->sendUtf8Text(payload);
        }
        history_.push_back(std::move(payload));
        if (history_.size() > historySize_) {
            history_.pop_front();
        }
    }

    void flush_() override {}

private:
    size_t historySize_;
    std::deque<std::string> history_;
    std::set<ix::WebSocket*> clients_;
};
