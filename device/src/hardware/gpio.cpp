#include "hardware/gpio.h"

#include <algorithm>

namespace {
    /// How soon a failed switch-off at the end of a pulse is retried
    constexpr Milliseconds kPulseRetry{1};
    /// Once the pulse thread has stopped (during destruction), a failed switch-off is retried in place this many times
    constexpr int kStoppedRetries = 100;
    /// Long timed waits can wake several milliseconds late (measured up to 5 ms for a 20 ms wait on macOS and in a
    /// Linux VM), while waits of 1 ms or less wake within about 0.3 ms. While a pulse is active the thread waits in
    /// steps of at most `kPulseStep`, then spins for the last `kPulseSpin`, so a pulse ends within microseconds of
    /// its deadline.
    constexpr Milliseconds kPulseStep{1};
    constexpr Milliseconds kPulseSpin{2};
}

Gpio::Gpio() {
    for (size_t i = 0; i < kInputCount; i++) {
        debouncers_[i] = Debouncer(kInputDebounce[i]);
    }
}

Gpio::~Gpio() {
    // Normally already stopped by the derived class, which owns the hardware `setOutput()` uses
    stopPulses();
}

void Gpio::poll() {
    // Taken before reading, so every edge up to `settleTime` (allowing for `edgeLatency_`) is read below
    const Clock::time_point settleTime = Clock::now() - edgeLatency_;
    readEdges();

    inputChanges_.swap(pendingChanges_);
    pendingChanges_.clear();
    for (size_t i = 0; i < kInputCount; i++) {
        if (const auto time = debouncers_[i].settle(settleTime)) {
            inputChanges_.push_back({static_cast<Input>(i), debouncers_[i].active(), *time});
        }
    }
    std::stable_sort(inputChanges_.begin(), inputChanges_.end(),
                     [](const InputChange& a, const InputChange& b) { return a.time < b.time; });
}

bool Gpio::state(Output output) const {
    std::lock_guard lock(mutex_);
    return outputs_[static_cast<size_t>(output)];
}

void Gpio::write(Output output, bool on) {
    std::lock_guard lock(mutex_);
    const size_t i = static_cast<size_t>(output);
    pulseEnds_[i].reset();
    if (apply(output, on) || on) {
        return;
    }

    // A failed switch-off is retried until it succeeds, so a valve is never left open by a transient error. `pulsing()`
    // stays true until then.
    if (!stopping_) {
        pulseEnds_[i] = Clock::now() + kPulseRetry;
        startPulseThread();
        return;
    }
    for (int attempt = 0; attempt < kStoppedRetries; attempt++) {
        std::this_thread::sleep_for(kPulseRetry);
        if (apply(output, false)) {
            return;
        }
    }
}

void Gpio::pulse(Output output, Clock::duration duration) {
    std::lock_guard lock(mutex_);
    const auto switchedOn = apply(output, true);
    if (!switchedOn) {
        return;
    }
    // Timed from the switch-on, so the output is on for `duration` regardless of how long the write took
    pulseEnds_[static_cast<size_t>(output)] = *switchedOn + duration;
    startPulseThread();
}

void Gpio::startPulseThread() {
    if (!pulseThread_.joinable() && !stopping_) {
        pulseThread_ = std::thread(&Gpio::runPulses, this);
    }
    wake_.notify_one();
}

bool Gpio::pulsing(Output output) const {
    std::lock_guard lock(mutex_);
    return pulseEnds_[static_cast<size_t>(output)].has_value();
}

void Gpio::resetOutputs() {
    for (size_t i = 0; i < kOutputCount; i++) {
        write(static_cast<Output>(i), false);
    }
}

std::vector<OutputChange> Gpio::takeOutputChanges() {
    std::lock_guard lock(mutex_);
    std::vector<OutputChange> changes;
    changes.swap(outputLog_);
    return changes;
}

void Gpio::setInitialLevel(Input input, bool active) {
    debouncers_[static_cast<size_t>(input)].reset(active);
}

void Gpio::inputEdge(Input input, bool active, Clock::time_point time) {
    Debouncer& debouncer = debouncers_[static_cast<size_t>(input)];
    if (const auto changed = debouncer.edge(active, time)) {
        pendingChanges_.push_back({input, debouncer.active(), *changed});
    }
}

void Gpio::stopPulses() {
    {
        std::lock_guard lock(mutex_);
        stopping_ = true;
    }
    wake_.notify_one();
    if (pulseThread_.joinable()) {
        pulseThread_.join();
    }
}

std::optional<Clock::time_point> Gpio::apply(Output output, bool on) {
    const size_t i = static_cast<size_t>(output);
    if (!setOutput(output, on)) {
        return std::nullopt;
    }
    const Clock::time_point time = Clock::now();
    if (outputs_[i] != on) {
        outputs_[i] = on;
        if (outputLog_.size() >= kOutputLogSize) {
            outputLog_.erase(outputLog_.begin());
        }
        outputLog_.push_back({output, on, time});
    }
    return time;
}

void Gpio::runPulses() {
    std::unique_lock lock(mutex_);
    while (!stopping_) {
        std::optional<Clock::time_point> next;
        for (const auto& end : pulseEnds_) {
            if (end && (!next || *end < *next)) {
                next = end;
            }
        }

        if (!next) {
            wake_.wait(lock);
            continue;
        }
        const Clock::time_point now = Clock::now();
        if (now < *next - kPulseSpin) {
            // Also woken by a new pulse, a cancelled one, or `stopPulses()`: the loop re-checks the deadlines
            wake_.wait_until(lock, std::min(*next - kPulseSpin, now + kPulseStep));
            continue;
        }

        // Spin without the lock, so outputs can still be used. A deadline changed meanwhile is re-checked below.
        const Clock::time_point deadline = *next;
        lock.unlock();
        while (Clock::now() < deadline) {
            std::this_thread::yield();
        }
        lock.lock();

        const Clock::time_point end = Clock::now();
        for (size_t i = 0; i < kOutputCount; i++) {
            if (pulseEnds_[i] && end >= *pulseEnds_[i]) {
                // A failed switch-off is retried, so a valve is never left open by a transient error
                if (apply(static_cast<Output>(i), false)) {
                    pulseEnds_[i].reset();
                } else {
                    pulseEnds_[i] = end + kPulseRetry;
                }
            }
        }
    }
}
