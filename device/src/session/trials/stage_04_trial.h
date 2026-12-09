#pragma once

#include "session/timer.h"
#include "session/trial.h"
#include "session/trials/utils/cue.h"
#include "session/trials/utils/reward_retrieval.h"

// Training stage 04: a same- or opposite-hemisphere cue is shown on a random display, and the other hemisphere's
// grating on the other display, so the vertical bars mark the correct lever. A press of the correct lever
// within the reaction window turns the cue off and starts a reward retrieval. A press of the other lever, or no press
// within the reaction window, is an error.
class Stage04Trial final : public Trial {
public:
    void begin(TrialContext& context) override;
    void update(TrialContext& context) override;

private:
    enum class Phase { Response, Reward };

    /// Ends the trial with the cue off and error feedback
    void fail(TrialContext& context);

    Phase phase_ = Phase::Response;
    Cue cue_;
    Clock::time_point cueAt_;
    Timer timer_;
    RewardRetrieval reward_;
};
