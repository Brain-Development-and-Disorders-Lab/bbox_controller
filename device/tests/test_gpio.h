#pragma once

#include <array>
#include <memory>
#include <mutex>
#include <vector>

#include "hardware/gpio_backend.h"

class FakeGpioBackend;

// Hardware state seen by a `FakeGpioBackend`. It is shared with the test and outlives the `Gpio` that owns the
// backend. It is locked: `Gpio`'s pulse thread sets outputs while the test reads them.
class FakeHardware {
public:
    /// What the backend's `open()` returns
    bool openSucceeds = true;
    /// Input levels reported by `open()`
    std::array<bool, kInputCount> initialLevels{};

    /// The level of every output pin
    std::array<bool, kOutputCount> pins() const {
        std::lock_guard lock(mutex_);
        return pins_;
    }
    /// Number of `setOutput()` calls, successful or not
    int setOutputCalls() const {
        std::lock_guard lock(mutex_);
        return setOutputCalls_;
    }
    /// Makes the next `count` attempts to switch an output off fail
    void failSwitchOffs(int count) {
        std::lock_guard lock(mutex_);
        failingSwitchOffs_ = count;
    }
    /// Makes every attempt to switch an output on fail, or succeed again
    void failSwitchOns(bool fail) {
        std::lock_guard lock(mutex_);
        failingSwitchOns_ = fail;
    }
    /// Queues an edge for the next `readEdges()`
    void addEdge(Input input, bool active, Clock::time_point time) {
        std::lock_guard lock(mutex_);
        edges_.push_back({input, active, time});
    }

private:
    friend class FakeGpioBackend;

    mutable std::mutex mutex_;
    std::array<bool, kOutputCount> pins_{};
    int setOutputCalls_ = 0;
    int failingSwitchOffs_ = 0;
    bool failingSwitchOns_ = false;
    std::vector<InputChange> edges_;
};

// A `GpioBackend` driven by a test through its `FakeHardware`
class FakeGpioBackend final : public GpioBackend {
public:
    explicit FakeGpioBackend(std::shared_ptr<FakeHardware> hardware) : hardware_(std::move(hardware)) {}

    bool open(std::array<bool, kInputCount>& levels) override {
        levels = hardware_->initialLevels;
        return hardware_->openSucceeds;
    }

    void readEdges(std::vector<InputChange>& edges) override {
        std::lock_guard lock(hardware_->mutex_);
        edges.insert(edges.end(), hardware_->edges_.begin(), hardware_->edges_.end());
        hardware_->edges_.clear();
    }

    bool setOutput(Output output, bool on) override {
        std::lock_guard lock(hardware_->mutex_);
        hardware_->setOutputCalls_++;
        if (!on && hardware_->failingSwitchOffs_ > 0) {
            hardware_->failingSwitchOffs_--;
            return false;
        }
        if (on && hardware_->failingSwitchOns_) {
            return false;
        }
        hardware_->pins_[static_cast<size_t>(output)] = on;
        return true;
    }

private:
    std::shared_ptr<FakeHardware> hardware_;
};
