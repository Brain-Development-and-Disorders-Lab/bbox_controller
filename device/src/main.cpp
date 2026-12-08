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
#include "network/access_point.h"
#include "network/dashboard_sink.h"
#include "network/device_name.h"
#include "platform.h"
#include "version.h"

namespace {
    constexpr int kDefaultPort = 8765;
    constexpr size_t kLogHistorySize = 200;

    struct Options {
        std::string name;  // Empty to generate one
        int port = kDefaultPort;
    };

    /// Parses `[--name <name>] [port]`
    /// @return Empty if an argument is invalid, the reason is logged
    std::optional<Options> parseArguments(int argc, char* argv[]) {
        Options options;
        for (int i = 1; i < argc; i++) {
            const std::string arg = argv[i];
            if (arg == "--name") {
                if (i + 1 >= argc) {
                    spdlog::error("--name requires a value");
                    return std::nullopt;
                }
                options.name = argv[++i];
                if (!isValidDeviceName(options.name)) {
                    spdlog::error("Invalid name: \"{}\", it must be 8 to 32 letters, digits, '_', or '-'",
                                  options.name);
                    return std::nullopt;
                }
                continue;
            }

            // The whole argument must be the number. "8765abc" is rejected.
            int port = 0;
            const auto [end, error] = std::from_chars(arg.data(), arg.data() + arg.size(), port);
            if (error != std::errc() || end != arg.data() + arg.size() || port <= 0 || port > 65535) {
                spdlog::error("Invalid port: {}", arg);
                return std::nullopt;
            }
            options.port = port;
        }
        return options;
    }

    /// Runs the device with logging set up
    /// @return Process exit code
    int run(int argc, char* argv[], const std::shared_ptr<DashboardSink>& dashboardSink) {
        spdlog::info("Behavior Box Device v{}", kDeviceVersion);
        if (kSimulated) {
            spdlog::info("[Target: macOS] Simulating hardware with the keyboard.");
        } else {
            spdlog::info("[Target: Raspberry Pi] Running on ARM Linux.");
        }

        auto options = parseArguments(argc, argv);
        if (!options) {
            return 1;
        }

        // Without --name a new name is generated on each start
        if (options->name.empty()) {
            options->name = generateDeviceName();
        }
        spdlog::info("Device name: {}", options->name);

        // Started before the application. The displays show the access point's address. If it fails, the device
        // keeps running on its existing network.
        if (!kSimulated) {
            startAccessPoint(options->name);
        }

        return Application(options->name, options->port, dashboardSink).run();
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
