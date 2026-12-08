#pragma once

#include <array>
#include <chrono>
#include <memory>
#include <optional>
#include <string>

#include <SDL3/SDL.h>
#include <nlohmann/json.hpp>

#include "diagnostics/test_runner.h"
#include "display/display_manager.h"
#include "hardware/gpio.h"
#include "hardware/gpio_backend.h"
#include "network/device_server.h"
#include "session/session_runner.h"
#include "simulation/simulator.h"
#include "storage/data_sync.h"
#include "storage/storage.h"

// All device components and management of the main loop
class Application {
public:
    /// @param name Device name, shown on the displays and sent to dashboards
    /// @param port WebSocket port the dashboard connects to
    /// @param logSink Forwards log messages to connected dashboards
    Application(std::string name, int port, std::shared_ptr<DashboardSink> logSink);

    /// Opens the displays and server, then runs the main loop until a window is closed, Esc is pressed, or the process
    /// receives SIGINT, SIGTERM, or SIGHUP
    /// @return Process exit code, non-zero if startup failed, the main loop ended on an unhandled error, or stopping
    /// the session failed
    int run();

private:
    // The GPIO backend for this build, and the simulated backend inside it when simulating
    struct Hardware {
        std::unique_ptr<GpioBackend> backend;
        SimulatedGpioBackend* simulated = nullptr;
    };

    /// The Pi's GPIO pins, or the simulator when not built for the Pi (see `kSimulated`)
    static Hardware createHardware();

    Application(std::string name, int port, std::shared_ptr<DashboardSink> logSink, Hardware hardware);

    /// Handles quitting (Esc or closing a window) and, when simulating, the keys standing in for the hardware
    void handleEvent(const SDL_Event& event);
    /// Dispatches a dashboard command to the session, data sync, or hardware tests
    void handleMessage(const nlohmann::json& message);
    /// Brings new dashboards up to date and shows the connection state on the displays
    void syncClients();
    /// The `device_info` message sent to each dashboard when it connects
    nlohmann::json deviceInfo() const;
    /// Broadcasts every input and output state, only when one has changed
    void publishInputState();
    /// Draws a frame on every display, with the simulator overlays when simulating
    void render();

    std::string name_;
    std::chrono::system_clock::time_point startedAt_ = std::chrono::system_clock::now();
    std::string address_;
    Gpio gpio_;
    std::unique_ptr<Simulator> simulator_;  // Null on the Pi
    DisplayManager displays_;
    DeviceServer server_;
    Storage storage_;
    DataSync dataSync_;
    TestRunner tests_;
    SessionRunner session_;

    bool running_ = true;
    int lastClientCount_ = -1;
    int lastConnectionCount_ = 0;
    // Every input's level, then every output's, as last sent. Empty to send the next state regardless.
    using InputState = std::array<bool, kInputCount + kOutputCount>;
    std::optional<InputState> lastInputState_;
};
