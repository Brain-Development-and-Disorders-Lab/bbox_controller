#pragma once

#include <optional>
#include <utility>

#include "session/timer.h"
#include "session/trial.h"
#include "session/trials/cue.h"
#include "session/trials/reward_retrieval.h"

// The lever task of training stages 2 to 4. A cue is shown at onset, which is the go cue. The first lever press after
// it within the reaction window turns the cue off. A rewarded press starts a reward retrieval. An unrewarded press, or
// no press within the reaction window, gives error feedback and ends the trial.
class LeverTrial : public Trial {
public:
    // Levers whose press is rewarded
    enum class RewardedLever { Either, Correct };
    // Cues shown, see `Cue`
    enum class Cues { SameHemisphere, EitherHemisphere };

    void begin(TrialContext& context) override;
    void update(TrialContext& context) override;

protected:
    LeverTrial(RewardedLever rewardedLever, Cues cues) : rewardedLever_(rewardedLever), cues_(cues) {}

private:
    enum class Phase { Response, Reward };

    /// The lever press accepted this frame that began after the cue, the earlier one if both levers were pressed
    std::optional<std::pair<Choice, Clock::time_point>> pressAfterCue(const TrialContext& context) const;
    /// Ends the trial with the cue off and error feedback
    void fail(TrialContext& context);

    const RewardedLever rewardedLever_;
    const Cues cues_;

    Phase phase_ = Phase::Response;
    Cue cue_;
    Clock::time_point cueAt_;
    Timer timer_;
    RewardRetrieval reward_;
};
