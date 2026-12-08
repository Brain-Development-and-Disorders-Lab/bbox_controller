#include "hardware/gpio.h"

#include <algorithm>
#include <utility>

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

Gpio::Gpio(std::unique_ptr<GpioBackend> backend) : backend_(std::move(backend)) {
    for (size_t i = 0; i < kInputCount; i++) {
        debouncers_[i] = Debouncer(kInputDebounce[i]);
    }
}

Gpio::~Gpio() {
    {
        std::lock_guard lock(mutex_);
        stopping_ = true;
    }
    wake_.notify_one();
    if (pulseThread_.joinable()) {
        pulseThread_.join();
    }
    // With the thread stopped, a failed switch-off is retried in place by `write()`
    resetOutputs();
}

bool Gpio::open() {
    std::array<bool, kInputCount> levels{};
    {
        std::lock_guard lock(mutex_);
        if (!backend_->open(levels)) {
            return false;
        }
        opened_ = true;
    }
    for (size_t i = 0; i < kInputCount; i++) {
        debouncers_[i].reset(levels[i]);
    }
    return true;
}

void Gpio::poll() {
    edges_.clear();
    Clock::time_point settleTime;
    {
        std::lock_guard lock(mutex_);
        // Taken before reading, so every edge up to `settleTime` (allowing for the backend's edge latency) is read
        settleTime = Clock::now() - backend_->edgeLatency();
        backend_->readEdges(edges_);
    }

    // An edge can complete the change before it, so changes are accepted while adding edges as well as after
    inputChanges_.clear();
    for (const InputEdge& edge : edges_) {
        Debouncer& debouncer = debouncers_[static_cast<size_t>(edge.input)];
        if (const auto time = debouncer.edge(edge.active, edge.time)) {
            inputChanges_.push_back({edge.input, debouncer.active(), *time});
        }
    }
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
    // Without the hardware there is nothing to switch, and a switch-off would be retried until shutdown gives up
    if (!opened_) {
        return;
    }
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

bool Gpio::pulse(Output output, Clock::duration duration) {
    std::lock_guard lock(mutex_);
    if (!opened_) {
        return false;
    }
    const auto switchedOn = apply(output, true);
    if (!switchedOn) {
        return false;
    }
    // Timed from the switch-on, so the output is on for `duration` regardless of how long the write took
    pulseEnds_[static_cast<size_t>(output)] = *switchedOn + duration;
    startPulseThread();
    return true;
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

std::optional<Clock::time_point> Gpio::apply(Output output, bool on) {
    const size_t i = static_cast<size_t>(output);
    if (!backend_->setOutput(output, on)) {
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
            // Also woken by a new pulse, a cancelled one, or the destructor: the loop re-checks the deadlines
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
