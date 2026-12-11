#include <charconv>
#include <memory>
#include <optional>
#include <string>
#include <system_error>

#include <spdlog/async.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>

#include "application.h"
#include "logging.h"
#include "network/dashboard_sink.h"
#include "platform.h"
#include "version.h"

namespace {
    constexpr int kDefaultPort = 8765;
    constexpr size_t kLogHistorySize = 200;

    /// Parses `[port]`
    /// @return Empty if the argument is invalid, the reason is logged
    std::optional<int> parsePort(int argc, char* argv[]) {
        if (argc < 2) {
            return kDefaultPort;
        }
        if (argc > 2) {
            spdlog::error("Usage: behavior_box_device [port]");
            return std::nullopt;
        }

        // The whole argument must be the number. "8765abc" is rejected.
        const std::string arg = argv[1];
        int port = 0;
        const auto [end, error] = std::from_chars(arg.data(), arg.data() + arg.size(), port);
        if (error != std::errc() || end != arg.data() + arg.size() || port <= 0 || port > 65535) {
            spdlog::error("Invalid port: {}", arg);
            return std::nullopt;
        }
        return port;
    }

    /// Runs the device with logging set up
    /// @return Process exit code
    int run(int argc, char* argv[], const std::shared_ptr<DashboardSink>& dashboardSink) {
        spdlog::info("Behavior Box Device v{}", kDeviceVersion);
        if (kSimulated) {
            spdlog::info("[Target: Simulated] Simulating hardware with the keyboard.");
        } else {
            spdlog::info("[Target: Raspberry Pi] Running on ARM Linux.");
        }

        const auto port = parsePort(argc, argv);
        if (!port) {
            return 1;
        }
        return Application(*port, dashboardSink).run();
    }
}

int main(int argc, char* argv[]) {
    // Log to the console and to connected dashboards
    auto dashboardSink = std::make_shared<DashboardSink>(kLogHistorySize);
    spdlog::init_thread_pool(8192, 1);
    const spdlog::sinks_init_list sinks{std::make_shared<spdlog::sinks::stdout_color_sink_mt>(), dashboardSink};
    auto logger = std::make_shared<spdlog::async_logger>(
        "device", sinks, spdlog::thread_pool(), spdlog::async_overflow_policy::overrun_oldest);
    spdlog::set_default_logger(logger);
    spdlog::register_logger(std::make_shared<spdlog::async_logger>(
        kSuccessLoggerName, sinks, spdlog::thread_pool(), spdlog::async_overflow_policy::overrun_oldest));

    const int result = run(argc, argv, dashboardSink);
    // Flushes the log queue before exiting
    spdlog::shutdown();
    return result;
}
