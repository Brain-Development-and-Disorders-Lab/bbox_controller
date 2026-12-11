#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "display/display_manager.h"
#include "hardware/gpio.h"
#include "session/protocol.h"
#include "session/session_data.h"

// Everything a trial can observe and control. Each trial starts with all outputs off and no gratings shown.
//
// Inputs are checked once per frame. `pressedAt()` is set for the whole frame a press was accepted in. Every
// input change, output change, and stimulus is recorded with when it actually happened, not with the frame it was
// handled in:
// - Input changes at their first edge, from the kernel's timestamps (see `Gpio` and `Debouncer`)
// - Output changes when the pin was set, including a pulse ending between frames
// - Stimuli when the frame showing them was presented, see `DisplayManager::presentedAt()`
//
// Stimulus request times (`stimOnTrigger_times`, `stimOffTrigger_times`) are the times of the `showGrating()` and
// `clearDisplays()` calls. Each recorded input change is also sent to the `Reporter` as an `input_event` message.
class TrialContext {
public:
    // Sends `input_event` messages to the dashboard
    using Reporter = std::function<void(const nlohmann::json& message)>;

    /// @param statistics The session's totals, updated as rewards and trials are recorded
    /// @param reporter Receives an `input_event` message for each input change recorded
    /// @param seed Seeds `coinFlip()`
    TrialContext(Gpio& gpio, DisplayManager& displays, Statistics& statistics, Reporter reporter, uint32_t seed);

    TrialContext(const TrialContext&) = delete;
    TrialContext& operator=(const TrialContext&) = delete;

    // ----- Inputs -----

    /// When the input's first press accepted this frame began, empty if it wasn't pressed this frame
    std::optional<Clock::time_point> pressedAt(Input input) const;

    // ----- Outputs -----

    /// Switches an output on or off, cancelling any pulse on it
    void setOutput(Output output, bool on);
    /// Switches on for `duration`, then off automatically
    /// @return False if the output could not be switched on
    bool pulse(Output output, Milliseconds duration);
    /// True until a pulse on `output` has ended
    bool pulsing(Output output) const;

    // ----- Displays -----

    /// Shows a grating. The first grating sets `stimOnTrigger_times` and `stimOn_times`, and the first on each display
    /// sets `contrastLeft` or `contrastRight`.
    /// @throws std::invalid_argument if the grating is invalid, see `validate()`
    void showGrating(DisplaySide side, const Grating& grating);
    /// Clears both displays, the first clear after a grating sets `stimOffTrigger_times` and `stimOff_times`
    void clearDisplays();

    // ----- Task events, recorded with IBL's trials definitions -----

    /// Enters a named state, e.g. "response", ending the previous one
    void enterState(const std::string& state);
    /// The cue telling the subject it can respond (`goCue_times`)
    /// @return The time recorded, for ignoring presses that began before the go cue
    Clock::time_point goCue();
    /// The subject's response (`response_times`, and `choice` if given), only the first response is kept
    /// @param time When the response happened, e.g. from `pressedAt()`
    void respond(Clock::time_point time, std::optional<Choice> choice = std::nullopt);
    /// The display the stimulus was shown on (`stimSide`)
    void recordStimulusSide(DisplaySide side);
    /// The only lever press rewarded (`correctChoice`), not set when any response is rewarded
    void setCorrectChoice(Choice choice);
    /// Opens the water valve for the stage's `valve_time_ms`. A reward is recorded only if the valve opened.
    void deliverWater();
    /// The lick that collected the reward (`rewardLick_times`), only the first is kept
    /// @param time When the lick began, from `pressedAt()`
    void rewardLick(Clock::time_point time);
    /// Positive feedback for a correct response (`feedback_times`, `feedbackType` 1)
    void rewardFeedback();
    /// Negative feedback for an incorrect or missing response (`feedback_times`, `feedbackType` -1)
    void errorFeedback();

    // ----- Stage and randomness -----

    /// The protocol's stage
    const Stage& stage() const { return *stage_; }
    /// True or false with equal probability
    bool coinFlip();

    // ----- Completion -----

    /// Ends the trial, the runner moves to the next one on the following frame
    void complete() { completed_ = true; }
    bool completed() const { return completed_; }

private:
    friend class SessionRunner;

    // ----- Called by `SessionRunner` -----

    /// Resets the hardware and starts recording a new trial
    /// @param stage Kept by reference until the next `begin()`
    /// @param trialNum From 0, across the whole session
    /// @param sessionStart Origin of the record's session times
    void begin(const Stage& stage, TrialType type, int trialNum, Clock::time_point sessionStart);
    /// Records the input changes from the last `Gpio::poll()`, output changes, and the times of stimuli presented
    /// since the last call. Call once per frame, before updating the trial.
    void sample();
    /// Resets the hardware, closes the trial's record, and counts it in the statistics if it completed
    /// @return The completed record, the context is left empty until the next `begin()`
    TrialRecord finish();
    /// Switches everything off and clears the gratings
    void reset();
    /// Since the trial began
    Milliseconds elapsed() const;

    /// The state entered and not yet ended, if any
    const std::string* openState() const;
    /// Ends the open state, if any, at `trialTime`
    void closeState(double trialTime);
    /// Seconds from the session's start to `time`, the current time by default
    double sessionTime(Clock::time_point time = Clock::now()) const;
    /// Seconds from the trial's start to `time`, the current time by default
    double trialTime(Clock::time_point time = Clock::now()) const;
    /// Records the output changes logged by `Gpio` since the last call as events
    void recordOutputs();
    /// Sends an `input_event` message for an input change
    /// @param event The event's name in the record, e.g. "nose_poke_on"
    void reportInput(const std::string& event, Clock::time_point time) const;
    /// Adds a stimulus event with its request time and display, its presentation time is set by `recordPresented()`
    void recordStimulus(DisplaySide side, nlohmann::json stimulus);
    /// Sets the time of each stimulus presented since it was requested, and the stimulus on and off times
    void recordPresented();

    Gpio& gpio_;
    DisplayManager& displays_;
    Statistics& statistics_;
    Reporter reporter_;
    std::mt19937 random_;

    const Stage* stage_ = nullptr;
    Clock::time_point sessionStart_;
    Clock::time_point startedAt_;
    bool completed_ = false;
    TrialRecord record_;

    // The first press of each input accepted this frame, timed at its first edge
    std::array<std::optional<Clock::time_point>, kInputCount> pressedAt_{};

    // A stimulus waiting for the frame that shows it
    struct PendingStimulus {
        size_t index;       // In `record_.stimuli`
        DisplaySide side;
        uint64_t frame;     // `DisplayManager::frameCount()` when requested
    };
    std::vector<PendingStimulus> pendingStimuli_;
};
