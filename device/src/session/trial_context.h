#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "display/display_manager.h"
#include "hardware/gpio.h"
#include "session/protocol.h"
#include "session/session_data.h"

// Everything a trial can observe and control. Each trial starts with all outputs off and blank displays.
//
// Inputs are checked once per frame, so `pressed()` stays true for the whole frame a press was accepted in. Every
// input change, output change, and stimulus is recorded with when it actually happened, not with the frame it was
// handled in:
// - Input changes at their first edge, from the kernel's timestamps (see `Gpio` and `Debouncer`)
// - Output changes when the pin was set, including a pulse ending between frames
// - Stimuli when the frame showing them was presented, see `DisplayManager::presentedAt()`
class TrialContext {
public:
    /// @param statistics The session's totals, updated as inputs, rewards, and trials are recorded
    TrialContext(Gpio& gpio, DisplayManager& displays, Statistics& statistics);

    TrialContext(const TrialContext&) = delete;
    TrialContext& operator=(const TrialContext&) = delete;

    // ----- Inputs -----

    /// Became active this frame
    bool pressed(Input input) const;
    /// When the input's first press accepted this frame began, empty if it wasn't pressed this frame
    std::optional<Clock::time_point> pressedAt(Input input) const;
    /// Became inactive this frame
    bool released(Input input) const;
    /// Currently active
    bool held(Input input) const;
    /// Either lever became active this frame
    bool anyLeverPressed() const;

    // ----- Outputs -----

    /// Switches an output on or off, cancelling any pulse on it
    void setOutput(Output output, bool on);
    /// Switches on for `duration`, then off automatically
    void pulse(Output output, Milliseconds duration);
    /// True until a pulse on `output` has ended
    bool pulsing(Output output) const;

    // ----- Displays -----

    /// Shows an image, the first stimulus shown sets `stimOn_times`
    /// @param image File name in `assets/stimuli`, PNG or BMP
    void showImage(DisplaySide side, const std::string& image);
    /// Fills with a color, the first stimulus shown sets `stimOn_times`
    void fillDisplay(DisplaySide side, SDL_Color color);
    /// Clears the stimuli, the first clear after a stimulus sets `stimOff_times`
    void clearDisplays(DisplaySide side = DisplaySide::Both);

    // ----- Task events, recorded with IBL's trials definitions -----

    /// Enters a named state, e.g. "iti" or "response", ending the previous one
    void enterState(const std::string& state);
    /// The cue telling the subject it can respond (`goCue_times`)
    /// @return The time recorded, for ignoring presses that began before the cue
    Clock::time_point goCue();
    /// The subject's response (`response_times` and `choice`), only the first response is kept
    /// @param time When the response happened, e.g. from `pressedAt()`, now if empty
    void respond(Choice choice, std::optional<Clock::time_point> time = std::nullopt);
    /// Opens the water valve for the trial's `valve_open_ms` (`feedback_times`, `feedbackType` 1)
    void deliverWater();
    /// True while the valve opened by `deliverWater()` is still open
    bool waterFlowing() const;
    /// Negative feedback for an incorrect or missing response (`feedback_times`, `feedbackType` -1)
    void errorFeedback();

    // ----- Timing -----

    /// The protocol's parameters with this trial's overrides applied
    const Parameters& parameters() const { return item_->parameters; }
    const TimelineItem& item() const { return *item_; }

    /// Since the trial began
    Milliseconds elapsed() const;
    /// Uniformly random between the bounds, inclusive, e.g. for ITI and cue durations. `parseProtocol()` ensures each
    /// minimum parameter is at most its maximum.
    Milliseconds randomDuration(int minimumMs, int maximumMs);

    // ----- Completion -----

    /// Ends the trial, the runner moves to the next one on the following frame
    void complete() { completed_ = true; }
    bool completed() const { return completed_; }

private:
    friend class SessionRunner;

    // ----- Called by `SessionRunner` -----

    /// Resets the hardware and starts recording a new trial
    /// @param trialNum From 0, across the whole session
    /// @param itemRepetition From 0, within the timeline item
    /// @param sessionStart Origin of the record's session times
    void begin(const TimelineItem& item, int trialNum, int itemRepetition, Clock::time_point sessionStart);
    /// Records the input changes from the last `Gpio::poll()`, output changes, and the times of stimuli presented
    /// since the last call. Call once per frame, before updating the trial.
    void sample();
    /// Resets the hardware, closes the trial's record, and counts it in the statistics if it completed
    /// @return The completed record, the context is left empty until the next `begin()`
    TrialRecord finish();
    /// Switches everything off and clears the displays
    void reset();

    /// Ends the open state, if any, at `trialTime`
    void closeState(double trialTime);
    /// Seconds from the session's start to `time`, now by default
    double sessionTime(Clock::time_point time = Clock::now()) const;
    /// Seconds from the trial's start to `time`, now by default
    double trialTime(Clock::time_point time = Clock::now()) const;
    /// Records the output changes logged by `Gpio` since the last call as events
    void recordOutputs();
    /// Adds a stimulus event with its request time and display, its presentation time is set by `recordPresented()`
    void recordStimulus(DisplaySide side, nlohmann::json stimulus);
    /// Sets the time of each stimulus presented since it was requested, and the stimulus on and off times
    void recordPresented();

    Gpio& gpio_;
    DisplayManager& displays_;
    Statistics& statistics_;
    std::mt19937 random_{std::random_device{}()};

    const TimelineItem* item_ = nullptr;
    Clock::time_point sessionStart_;
    Clock::time_point startedAt_;
    bool completed_ = false;
    TrialRecord record_;

    // The first press and release of each input accepted this frame, timed at their first edge
    std::array<std::optional<Clock::time_point>, kInputCount> pressedAt_{};
    std::array<std::optional<Clock::time_point>, kInputCount> releasedAt_{};

    // A stimulus waiting for the frame that shows it
    struct PendingStimulus {
        size_t index;       // In `record_.stimuli`
        DisplaySide side;
        uint64_t frame;     // `DisplayManager::frameCount()` when requested
    };
    std::vector<PendingStimulus> pendingStimuli_;
};
