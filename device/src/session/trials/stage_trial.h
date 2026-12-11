#pragma once

#include <optional>

#include "session/timer.h"
#include "session/trial.h"

// One trial of the protocol's stage, see `Stage` in `session/protocol.h`:
// 1. Stimulus onset: a grating is shown on a random display (the other blank), with the go cue.
//    - `VerticalOnly`: vertical bars; correct lever is on the same side.
//    - `VerticalAndHorizontal`: a second coin flip picks vertical bars (correct lever same side) or horizontal bars
//      (correct lever opposite side), giving four equally likely trial types.
// 2. Response: a lever press within the response window. Either lever, or only the correct lever, is accepted.
//    Stages that accept no response skip this phase.
// 3. Reward retrieval after a correct response, or at onset without a response phase: water is delivered and the trial
//    waits for a lick within the retrieval window. Without a response phase the lick is the response, and no lick is an
//    error.
// 4. Error timeout after an error, if enabled: all outputs off and the displays blank.
// The trial completes once the water valve has closed.
//
// A trial corrected for bias (see `StageBiasCorrection`) rewards only the lever it is given, recorded as the correct
// choice. The first lever press is the response, and the other lever is an error. The stimulus is unchanged.
class StageTrial final : public Trial {
public:
    /// @param biasCorrection The only lever rewarded, from `biasCorrection()`, empty for an uncorrected trial
    explicit StageTrial(std::optional<Choice> biasCorrection = std::nullopt) : requiredChoice_(biasCorrection) {}

    void begin(TrialContext& context) override;
    void update(TrialContext& context) override;

private:
    // `Done` waits for the water valve to close
    enum class Phase { Response, Reward, ErrorTimeout, Done };

    /// Shows the stage's stimulus, if it has one, on a random side, and sets `requiredChoice_` via `correctChoice()`
    /// if only the correct lever is rewarded
    void showStimulus(TrialContext& context);
    /// The correct lever: same side as a vertical grating, opposite side for a horizontal grating
    Choice correctChoice() const {
        const Choice same = stimulusSide_ == DisplaySide::Left ? Choice::Left : Choice::Right;
        return isHorizontal_ ? (same == Choice::Left ? Choice::Right : Choice::Left) : same;
    }
    /// Clears the displays if the stimulus is shown
    void hideStimulus(TrialContext& context);
    void updateResponse(TrialContext& context);
    /// Enters reward retrieval: delivers water, switches on the reward phase's outputs, and waits for a lick
    void startReward(TrialContext& context);
    /// Ends reward retrieval at the first lick that began after the reward, or when the retrieval window ends
    void updateReward(TrialContext& context);
    /// Error feedback, then the error timeout if enabled
    void fail(TrialContext& context);
    /// Switches everything off and waits for the water valve
    void end(TrialContext& context);

    Phase phase_ = Phase::Response;
    DisplaySide stimulusSide_ = DisplaySide::Left;  // The grating's display, unused without a stimulus
    bool isHorizontal_ = false;                     // True when the grating is horizontal (VerticalAndHorizontal only)
    std::optional<Choice> requiredChoice_;           // The only lever rewarded, empty if either lever is rewarded
    bool stimulusShown_ = false;
    Clock::time_point goCueAt_;
    Clock::time_point rewardAt_;
    Timer timer_;  // The response window, the retrieval window, or the error timeout
};

/// The lever the next training trial requires, from the lever presses counted since the start of the last training
/// trial. Empty if bias correction is disabled, neither lever was pressed at least `maxPresses` times, or both were.
std::optional<Choice> biasCorrection(const StageBiasCorrection& correction, int leftPresses, int rightPresses);
