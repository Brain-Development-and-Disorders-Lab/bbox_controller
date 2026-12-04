// Pi build only, libgpiod is not available on macOS
#ifdef TARGET_PI

#include "hardware/pi_gpio.h"

#include <exception>
#include <string>

#include <spdlog/spdlog.h>

#include "hardware/pins.h"

namespace {
    /// Edge events the kernel holds for the request between reads, its maximum. The kernel drops the oldest event
    /// when full, which only a burst of bounces far longer than a frame could cause.
    constexpr size_t kKernelEventBufferSize = 1024;
    /// Events read from the kernel per call
    constexpr size_t kReadBufferSize = 64;
    /// The kernel timestamps an edge in its interrupt handler and queues it from a threaded handler shortly after.
    /// Settling waits this long so an edge already timestamped but not yet queued is not missed.
    constexpr Milliseconds kEdgeLatency{1};

    /// The input on a line offset, empty for an output
    std::optional<size_t> inputIndex(unsigned int offset) {
        for (size_t i = 0; i < kInputCount; i++) {
            if (pins::kInputs[i].gpio == offset) {
                return i;
            }
        }
        return std::nullopt;
    }
}

PiGpio::PiGpio() : events_(kReadBufferSize) {
    edgeLatency_ = kEdgeLatency;
}

PiGpio::~PiGpio() {
    stopPulses();
    // Released pins keep their last value, outputs are switched off first
    resetOutputs();
}

bool PiGpio::open() {
    gpiod::line::offsets inputOffsets;
    try {
        gpiod::chip chip(pins::kChipPath);
        const std::string label = chip.get_info().label();
        if (label != pins::kChipLabel) {
            spdlog::error("[GPIO] {} is \"{}\", not \"{}\", is this a Raspberry Pi 5?", pins::kChipPath, label,
                          pins::kChipLabel);
            return false;
        }

        auto builder = chip.prepare_request();
        builder.set_request_config(gpiod::request_config()
                                       .set_consumer("behavior_box_device")
                                       .set_event_buffer_size(kKernelEventBufferSize));
        for (const auto& pin : pins::kInputs) {
            builder.add_line_settings(pin.gpio, gpiod::line_settings()
                                                    .set_direction(gpiod::line::direction::INPUT)
                                                    .set_bias(gpiod::line::bias::PULL_UP)
                                                    .set_active_low(pin.activeLow)
                                                    .set_edge_detection(gpiod::line::edge::BOTH)
                                                    .set_event_clock(gpiod::line::clock::MONOTONIC));
            inputOffsets.push_back(pin.gpio);
        }
        for (const auto& pin : pins::kOutputs) {
            builder.add_line_settings(pin.gpio, gpiod::line_settings()
                                                    .set_direction(gpiod::line::direction::OUTPUT)
                                                    .set_active_low(pin.activeLow)
                                                    .set_output_value(gpiod::line::value::INACTIVE));
        }

        std::lock_guard lock(mutex_);
        request_ = builder.do_request();

        // Edge events start once the request is made. An edge between the request and this read is both queued and
        // reflected in the level read here, so the debouncer sees a burst ending at the starting level and reports no
        // change for it.
        const auto values = request_->get_values(inputOffsets);
        for (size_t i = 0; i < kInputCount; i++) {
            setInitialLevel(static_cast<Input>(i), values[i] == gpiod::line::value::ACTIVE);
        }
    } catch (const std::exception& error) {
        // Common causes: the user is not in the `gpio` group, or a pin is claimed by another process
        spdlog::error("[GPIO] Unable to claim the GPIO pins: {}", error.what());
        return false;
    }

    spdlog::info("[GPIO] Claimed pins on {}", pins::kChipPath);
    return true;
}

bool PiGpio::setOutput(Output output, bool on) {
    if (!request_) {
        return false;
    }

    const size_t i = static_cast<size_t>(output);
    try {
        request_->set_value(pins::kOutputs[i].gpio, on ? gpiod::line::value::ACTIVE : gpiod::line::value::INACTIVE);
        writeFailing_[i] = false;
        return true;
    } catch (const std::exception& error) {
        // A failed pulse switch-off is retried every millisecond, so only the first failure is logged
        if (!writeFailing_[i]) {
            spdlog::error("[GPIO] Unable to switch {} {}: {}", kOutputNames[i], on ? "on" : "off", error.what());
            writeFailing_[i] = true;
        }
        return false;
    }
}

void PiGpio::readEdges() {
    std::lock_guard lock(mutex_);
    if (!request_) {
        return;
    }

    try {
        while (request_->wait_edge_events(std::chrono::nanoseconds(0))) {
            request_->read_edge_events(events_);
            for (const gpiod::edge_event& event : events_) {
                const auto i = inputIndex(event.line_offset());
                if (!i) {
                    continue;
                }

                const unsigned long seqno = event.line_seqno();
                if (lastSeqno_[*i] && seqno != *lastSeqno_[*i] + 1) {
                    spdlog::warn("[GPIO] {} lost {} edge(s), the kernel's event buffer overflowed", kInputNames[*i],
                                 seqno - *lastSeqno_[*i] - 1);
                }
                lastSeqno_[*i] = seqno;

                const Clock::time_point time(
                    std::chrono::duration_cast<Clock::duration>(std::chrono::nanoseconds(event.timestamp_ns().ns())));
                inputEdge(static_cast<Input>(*i), event.type() == gpiod::edge_event::event_type::RISING_EDGE, time);
            }
        }
        readFailing_ = false;
    } catch (const std::exception& error) {
        // Inputs keep their last level
        if (!readFailing_) {
            spdlog::error("[GPIO] Unable to read input edges: {}", error.what());
            readFailing_ = true;
        }
    }
}

#endif
