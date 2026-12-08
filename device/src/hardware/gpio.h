#pragma once

#include <array>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

#include "hardware/channels.h"
#include "hardware/debouncer.h"
#include "hardware/gpio_backend.h"

// The box's inputs and outputs, the same on every platform. The hardware itself is a `GpioBackend`: the Raspberry
// Pi's GPIO pins, or the simulator.
//
// Inputs are debounced from timestamped edges, see `Debouncer`. Outputs are set immediately, and a pulse is switched
// off by a background thread at its deadline rather than at the next frame. Every output change is logged with its
// time for the session record.
//
// Inputs are main-thread only. Outputs may be used from any thread.
class Gpio {
public:
    explicit Gpio(std::unique_ptr<GpioBackend> backend);
    /// Stops the pulse thread and switches every output off, since released pins keep their last value
    ~Gpio();

    Gpio(const Gpio&) = delete;
    Gpio& operator=(const Gpio&) = delete;

    /// Claims the hardware and reads the inputs' starting levels, called once before the main loop starts. Until it
    /// succeeds, `write()` and `pulse()` do nothing.
    /// @return False if the hardware can't be used, the reason is logged
    bool open();

    /// Reads the input edges since the last call and accepts the changes that have settled. Called once per frame,
    /// before anything reads an input.
    void poll();

    /// True while the input is active, e.g. a lever is pressed, as of the last `poll()`
    bool read(Input input) const { return debouncers_[static_cast<size_t>(input)].active(); }
    /// The changes accepted by the last `poll()`, in time order for each input. A change may have begun in an earlier
    /// frame, since it is only accepted once it has lasted the debounce period.
    const std::vector<InputChange>& inputChanges() const { return inputChanges_; }

    /// True while the output is switched on
    bool state(Output output) const;
    /// Switches an output on or off, cancelling any pulse on it. A failed switch-off is retried every millisecond
    /// until it succeeds.
    void write(Output output, bool on);
    /// Switches an output on, and off again once `duration` has passed
    /// @return False if the output could not be switched on, or `open()` has not succeeded
    bool pulse(Output output, Clock::duration duration);
    /// True until a pulse on `output` has ended
    bool pulsing(Output output) const;
    /// Switches every output off, cancelling any pulses
    void resetOutputs();

    /// Output changes since the last call, in time order. Up to `kOutputLogSize` are kept, the oldest are dropped.
    std::vector<OutputChange> takeOutputChanges();

private:
    static constexpr size_t kOutputLogSize = 1024;

    /// Sets an output and logs the change, with `mutex_` held
    /// @return When the pin was set, empty if it couldn't be
    std::optional<Clock::time_point> apply(Output output, bool on);
    /// Starts the pulse thread if needed and wakes it to re-check the deadlines, with `mutex_` held
    void startPulseThread();
    /// The pulse thread: switches pulsed outputs off at their deadlines, and retries failed switch-offs
    void runPulses();

    // Declared first so it is destroyed last, after the pulse thread has stopped
    std::unique_ptr<GpioBackend> backend_;
    /// Guards the backend, the outputs, and the output log
    mutable std::mutex mutex_;

    // Main thread only
    std::array<Debouncer, kInputCount> debouncers_;
    std::vector<InputChange> edges_;  // Reused by `poll()`
    std::vector<InputChange> inputChanges_;

    // Guarded by `mutex_`
    std::array<bool, kOutputCount> outputs_{};
    std::array<std::optional<Clock::time_point>, kOutputCount> pulseEnds_{};
    std::vector<OutputChange> outputLog_;
    bool opened_ = false;
    bool stopping_ = false;

    std::condition_variable wake_;
    std::thread pulseThread_;  // Started by the first pulse
};
