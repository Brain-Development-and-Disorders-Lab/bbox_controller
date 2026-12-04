#pragma once

#include <array>
#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

#include "hardware/debouncer.h"
#include "timing.h"

// Digital inputs read from the behavior box
enum class Input { LeftLever, RightLever, NosePoke };
constexpr size_t kInputCount = 3;

// Digital outputs driven by the device
enum class Output { LeftLeverLight, RightLeverLight, NoseLight, WaterValve };
constexpr size_t kOutputCount = 4;

// Names used in messages to the dashboard, matching `InputChannel` in `dashboard/types/index.d.ts`
constexpr std::array<const char*, kInputCount> kInputNames = {"left_lever", "right_lever", "nose_poke"};
constexpr std::array<const char*, kOutputCount> kOutputNames = {
    "left_lever_light", "right_lever_light", "nose_light", "water_valve"};

/// Debounce period of each input, in the order of the `Input` enum. An input must hold a new level for this long to
/// change, so shorter presses or beam breaks are ignored. Zero disables debouncing for that input.
constexpr std::array<Milliseconds, kInputCount> kInputDebounce = {
    Milliseconds(10),  // Left lever
    Milliseconds(10),  // Right lever
    Milliseconds(10),  // Nose poke
};

// A debounced input change, timed at its first edge
struct InputChange {
    Input input;
    bool active;
    Clock::time_point time;
};

// An output switched on or off, timed when the hardware was set
struct OutputChange {
    Output output;
    bool on;
    Clock::time_point time;
};

// Hardware-independent access to the box's inputs and outputs.
//
// Inputs are debounced from timestamped edges, see `Debouncer`. Outputs are set immediately, and a pulse is switched
// off by a background thread at its deadline rather than at the next frame. Every output change is logged with its
// time for the session record.
//
// Inputs are main-thread only. Outputs may be used from any thread.
class Gpio {
public:
    Gpio();
    /// Derived classes must call `stopPulses()` in their destructor, the pulse thread calls `setOutput()`
    virtual ~Gpio();

    Gpio(const Gpio&) = delete;
    Gpio& operator=(const Gpio&) = delete;

    /// Claims the hardware and reads the inputs' starting levels, called once before the main loop starts
    /// @return False if the hardware can't be used, the reason is logged
    virtual bool open() { return true; }

    /// Reads the input edges since the last call and accepts the changes that have settled. Called once per frame,
    /// before anything reads an input.
    void poll();

    /// True while the input is active, e.g. a lever is pressed, as of the last `poll()`
    bool read(Input input) const { return debouncers_[static_cast<size_t>(input)].active(); }
    /// The changes accepted by the last `poll()`, in time order. A change may have begun in an earlier frame, since
    /// it is only accepted once it has lasted the input's debounce period.
    const std::vector<InputChange>& inputChanges() const { return inputChanges_; }

    /// True while the output is switched on
    bool state(Output output) const;
    /// Switches an output on or off, cancelling any pulse on it. A failed switch-off is retried every millisecond
    /// until it succeeds.
    void write(Output output, bool on);
    /// Switches an output on, and off again once `duration` has passed
    void pulse(Output output, Clock::duration duration);
    /// True until a pulse on `output` has ended
    bool pulsing(Output output) const;
    /// Switches every output off, cancelling any pulses
    void resetOutputs();

    /// Output changes since the last call, in time order. Up to `kOutputLogSize` are kept, the oldest are dropped.
    std::vector<OutputChange> takeOutputChanges();

protected:
    /// Sets the output's pin. Called with `mutex_` held, from the main thread or the pulse thread.
    /// @return False if the pin couldn't be set, the reason is logged
    virtual bool setOutput(Output output, bool on) = 0;
    /// Reads the hardware's input edges and passes each to `inputEdge()`, called by `poll()`
    virtual void readEdges() {}

    /// Sets an input's level with no change in progress, e.g. from a read in `open()`
    void setInitialLevel(Input input, bool active);
    /// Adds an edge, in time order, from `readEdges()` or a simulated input
    void inputEdge(Input input, bool active, Clock::time_point time);
    /// Stops the pulse thread, leaving the outputs as they are
    void stopPulses();

    /// Edges timestamped before `poll()` may still be on their way from the kernel, so changes are settled this long
    /// before the time `poll()` started
    Clock::duration edgeLatency_{};
    /// Guards the outputs, the output log, and the hardware
    mutable std::mutex mutex_;

private:
    static constexpr size_t kOutputLogSize = 1024;

    /// Sets an output and logs the change, with `mutex_` held
    /// @return When the pin was set, empty if it couldn't be
    std::optional<Clock::time_point> apply(Output output, bool on);
    /// Starts the pulse thread if needed and wakes it to re-check the deadlines, with `mutex_` held
    void startPulseThread();
    /// The pulse thread: switches pulsed outputs off at their deadlines, and retries failed switch-offs
    void runPulses();

    // Main thread only
    std::array<Debouncer, kInputCount> debouncers_;
    std::vector<InputChange> inputChanges_;
    // Accepted by `inputEdge()` since the last `poll()`, moved to `inputChanges_` by the next
    std::vector<InputChange> pendingChanges_;

    // Guarded by `mutex_`
    std::array<bool, kOutputCount> outputs_{};
    std::array<std::optional<Clock::time_point>, kOutputCount> pulseEnds_{};
    std::vector<OutputChange> outputLog_;
    bool stopping_ = false;

    std::condition_variable wake_;
    std::thread pulseThread_;  // Started by the first pulse
};
