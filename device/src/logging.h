#pragma once

#include <memory>
#include <utility>

#include <spdlog/spdlog.h>

// spdlog has no success level. `DashboardSink` reports this logger's messages as "success".
inline constexpr const char* kSuccessLoggerName = "success";

template <typename... Args>
void logSuccess(spdlog::format_string_t<Args...> format, Args&&... args) {
    std::shared_ptr<spdlog::logger> logger = spdlog::get(kSuccessLoggerName);
    if (!logger) {
        logger = spdlog::default_logger();
    }
    logger->info(format, std::forward<Args>(args)...);
}
