#pragma once

#include <optional>

#include "timing.h"

// Debounces one input from its timestamped edges, without losing the time of the change.
//
// Edges closer together than the debounce period form a burst. Once the input has had no edge for the period, the
// burst has settled: if the input ended at a new level it changed, at the time of the burst's first edge, otherwise
// the burst was a glitch and is ignored. A change is therefore reported one period after its last edge, but with the
// time of its first. Changes shorter than the period are ignored.
//
// Only the level after a burst's last edge is used, so edges reported with the wrong level, e.g. when the kernel reads
// the level after a later bounce, do not affect the result.
class Debouncer {
public:
    explicit Debouncer(Clock::duration period = {}) : period_(period) {}

    /// Sets the level with no change in progress, e.g. from a read when the input is opened
    void reset(bool active) {
        stable_ = active;
        raw_ = active;
        burstStart_.reset();
    }

    /// The debounced level
    bool active() const { return stable_; }

    /// Adds an edge. Edges must be added in time order.
    /// @param active The input's level after the edge
    /// @return The time of a change completed by the gap before this edge, the new level is `active()`
    std::optional<Clock::time_point> edge(bool active, Clock::time_point time) {
        const auto settled = settle(time);
        raw_ = active;
        lastEdge_ = time;
        if (!burstStart_) {
            burstStart_ = time;
        }
        return settled;
    }

    /// Completes a burst that has had no edge for the period by `now`
    /// @return The time of the change if the burst ended at a new level, the new level is `active()`
    std::optional<Clock::time_point> settle(Clock::time_point now) {
        if (!burstStart_ || now - lastEdge_ < period_) {
            return std::nullopt;
        }
        const Clock::time_point start = *burstStart_;
        burstStart_.reset();
        if (raw_ == stable_) {
            return std::nullopt;
        }
        stable_ = raw_;
        return start;
    }

private:
    Clock::duration period_;
    bool stable_ = false;
    bool raw_ = false;
    Clock::time_point lastEdge_;
    std::optional<Clock::time_point> burstStart_;  // Set while a burst is in progress
};
