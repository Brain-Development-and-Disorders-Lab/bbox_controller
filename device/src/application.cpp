#include "application.h"

#include <atomic>
#include <filesystem>
#include <stdexcept>
#include <system_error>
#include <utility>

#include <signal.h>
#include <sys/utsname.h>

#include <SDL3_ttf/SDL_ttf.h>
#include <spdlog/spdlog.h>

#include "network/network_info.h"
#include "platform.h"
#include "version.h"

#ifdef TARGET_PI
    #include "hardware/gpio_backend_pi.h"
#endif

namespace {
    /// The signal that requested a stop, or 0. Lock-free, safe to set from a signal handler on any thread.
    std::atomic<int> stopSignal{0};
    static_assert(std::atomic<int>::is_always_lock_free);

    void handleStopSignal(int number) {
        stopSignal = number;
    }

    /// SIGINT (Ctrl-C), SIGTERM (kill, systemd), and SIGHUP (a closed SSH session) end the main loop. The normal
    /// shutdown then switches the outputs off. Released GPIO lines keep their last value.
    void installStopSignalHandlers() {
        struct sigaction action = {};
        action.sa_handler = handleStopSignal;
        sigemptyset(&action.sa_mask);
        for (const int number : {SIGINT, SIGTERM, SIGHUP}) {
            if (sigaction(number, &action, nullptr) != 0) {
                spdlog::warn("Failed to install the handler for signal {}", number);
            }
        }
    }
}

Application::Hardware Application::createHardware() {
    #ifdef TARGET_PI
        return {std::make_unique<PiGpioBackend>(), nullptr};
    #else
        auto backend = std::make_unique<SimulatedGpioBackend>();
        SimulatedGpioBackend* simulated = backend.get();
        return {std::move(backend), simulated};
    #endif
}

Application::Application(int port, std::shared_ptr<DashboardSink> logSink)
    : Application(port, std::move(logSink), createHardware()) {}

Application::Application(int port, std::shared_ptr<DashboardSink> logSink, Hardware hardware)
    : addresses_({hostName() + ".local:" + std::to_string(port), localIpAddress() + ":" + std::to_string(port)}),
      gpio_(std::move(hardware.backend)),
      simulator_(hardware.simulated ? std::make_unique<Simulator>(*hardware.simulated, gpio_) : nullptr),
      server_(port, std::move(logSink)),
      dataSync_(storage_, [this](const nlohmann::json& message) { server_.broadcast(message); }),
      tests_(gpio_, displays_,
             [this](const std::string& test, const std::string& state) {
                 server_.broadcast({{"type", "test_state"}, {"test", test}, {"state", state}});
             }),
      session_(gpio_, displays_, storage_.root(),
               [this](const nlohmann::json& message) { server_.broadcast(message); }) {}

int Application::run() {
    // Stop signals end the main loop. SDL's own signal handlers are disabled.
    installStopSignalHandlers();
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    // SDL uses XWayland on compositors without fifo-v1, delaying the second display
    if (!kSimulated) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "wayland,x11");
    }
    if (!SDL_Init(SDL_INIT_VIDEO) || !TTF_Init()) {
        spdlog::error("[Display] Failed to initialize SDL: {}", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    // Startup fails if the GPIO pins, displays, or server cannot be opened
    if (!gpio_.open() || !displays_.open(kSimulated) || !server_.start()) {
        displays_.close();
        TTF_Quit();
        SDL_Quit();
        return 1;
    }

    // An exception escaping the loop ends it. The shutdown below still runs.
    int result = 0;
    try {
        while (running_ && stopSignal == 0) {
            SDL_Event event;
            while (SDL_PollEvent(&event)) {
                handleEvent(event);
            }

            gpio_.poll();

            for (const auto& message : server_.takeMessages()) {
                handleMessage(message);
            }

            tests_.update();
            session_.update();
            dataSync_.update();
            syncClients();
            publishInputState();
            render();
        }
    } catch (const std::exception& error) {
        spdlog::critical("Unhandled error in the main loop: {}", error.what());
        result = 1;
    } catch (...) {
        spdlog::critical("Unhandled error in the main loop");
        result = 1;
    }

    if (stopSignal != 0) {
        spdlog::info("Received signal {}", stopSignal.load());
    }
    spdlog::info("Shutting down...");
    // A failure while recording the session does not skip switching the outputs off
    try {
        session_.stop();
    } catch (const std::exception& error) {
        spdlog::error("[Session] Failed to stop the session: {}", error.what());
        result = 1;
    }
    gpio_.resetOutputs();
    server_.stop();
    displays_.close();
    TTF_Quit();
    SDL_Quit();
    return result;
}

void Application::handleEvent(const SDL_Event& event) {
    // Closing either simulator window shuts down the device. SDL sends a quit event only once every window is closed.
    if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
        running_ = false;
        return;
    }

    // Esc quits on every target. A running session is stopped and recorded during shutdown.
    if (event.type == SDL_EVENT_KEY_DOWN && event.key.scancode == SDL_SCANCODE_ESCAPE) {
        spdlog::info("Esc pressed, quitting");
        running_ = false;
        return;
    }

    // When simulating, held keys represent the device inputs and lights
    if (simulator_ && (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP)) {
        simulator_->handleKey(event.key);
    }
}

void Application::handleMessage(const nlohmann::json& message) {
    // A missing or mistyped field, or an invalid protocol, throws. The message is dropped and the device keeps running.
    std::string command;
    try {
        command = message.value("command", "");

        if (command == "session_start") {
            // The dashboard and device are released together. Sessions run only when both are the same version.
            // Dashboards v1.4.0 and earlier don't send their version and are rejected.
            const std::string dashboardVersion = message.value("dashboard_version", "");
            if (dashboardVersion != kDeviceVersion) {
                throw std::invalid_argument("dashboard version " + (dashboardVersion.empty() ? "unknown" : dashboardVersion) +
                                            " does not match device version " + kDeviceVersion +
                                            ", install the same release on both");
            }
            const SoftwareBuild dashboard{dashboardVersion, message.at("dashboard_commit").get<std::string>()};
            Protocol protocol = parseProtocol(message.at("protocol"));
            const DisplaySettings displaySettings = parseDisplaySettings(message.at("display_settings"));
            std::string subject = message.at("subject").get<std::string>();
            if (subject.find_first_not_of(" \t\r\n") == std::string::npos) {
                throw std::invalid_argument("a subject is required");
            }
            // Running tests are stopped. Tests and sessions use the same outputs and displays.
            tests_.cancelAll();
            session_.start(std::move(protocol), std::move(subject), displaySettings, dashboard);
        } else if (command == "session_stop") {
            session_.stop();
        } else if (command == "data_sync") {
            dataSync_.start(message.value("exclude", std::vector<std::string>{}), session_.activeSessionPath());
        } else if (TestRunner::isTest(command)) {
            if (session_.running()) {
                tests_.reject(command, "a session is running");
            } else {
                // Only the display test has display settings
                const DisplaySettings displaySettings = command == "test_displays"
                                                            ? parseDisplaySettings(message.at("display_settings"))
                                                            : DisplaySettings{};
                // Input tests ignore the parameter
                const int durationMs = TestRunner::hasDuration(command) ? wholeNumber(message, "parameter") : 0;
                tests_.start(command, durationMs, displaySettings);
            }
        } else {
            // Only the command name is logged
            spdlog::warn("[Networking] Unknown command: \"{}\"", command);
        }
    } catch (const std::exception& error) {
        spdlog::error("[Networking] Invalid message for command \"{}\": {}", command, error.what());
    }
}

void Application::syncClients() {
    // New dashboards are sent the device info, the session state, the session's trial records, and the input state.
    // Between connections, the input state is sent only when it changes.
    const int connectionCount = server_.connectionCount();
    if (connectionCount != lastConnectionCount_) {
        lastConnectionCount_ = connectionCount;
        lastInputState_.reset();
        server_.broadcast(deviceInfo());
        session_.publishState();
        session_.publishTrialRecords();
    }

    const int clientCount = server_.clientCount();
    if (clientCount != lastClientCount_) {
        lastClientCount_ = clientCount;
        std::vector<std::string> lines = {clientCount > 0 ? "Connected to Dashboard" : "Waiting for connection..."};
        lines.insert(lines.end(), addresses_.begin(), addresses_.end());
        displays_.setMessage(std::move(lines));
    }
}

nlohmann::json Application::deviceInfo() const {
    utsname system{};
    const std::string os = uname(&system) == 0 ? std::string(system.sysname) + " " + system.release : "Unknown";

    // Free space is a snapshot at connection time, -1 if it can't be read
    std::error_code error;
    const auto space = std::filesystem::space(storage_.root(), error);
    const long long storageFree = error ? -1 : static_cast<long long>(space.available);

    return {
        {"type", "device_info"},
        {"version", kDeviceVersion},
        {"simulated", kSimulated},
        {"hostname", hostName()},
        {"os", os},
        {"started_at", std::chrono::duration_cast<std::chrono::milliseconds>(startedAt_.time_since_epoch()).count()},
        {"storage_free_bytes", storageFree},
    };
}

void Application::publishInputState() {
    // Compared every frame. The message is built only when the state changed.
    InputState state{};
    for (size_t i = 0; i < kInputCount; i++) {
        state[i] = gpio_.read(static_cast<Input>(i));
    }
    for (size_t i = 0; i < kOutputCount; i++) {
        state[kInputCount + i] = gpio_.state(static_cast<Output>(i));
    }
    if (state == lastInputState_) {
        return;
    }
    lastInputState_ = state;

    nlohmann::json channels;
    for (size_t i = 0; i < kInputCount; i++) {
        channels[kInputNames[i]] = state[i];
    }
    for (size_t i = 0; i < kOutputCount; i++) {
        channels[kOutputNames[i]] = state[kInputCount + i];
    }
    server_.broadcast({{"type", "input_state"}, {"state", channels}});
}

void Application::render() {
    if (simulator_) {
        displays_.render([this](size_t index, SDL_Renderer* renderer, TextRenderer& text) {
            simulator_->drawOverlay(index, renderer, text);
        });
    } else {
        displays_.render();
    }
}
