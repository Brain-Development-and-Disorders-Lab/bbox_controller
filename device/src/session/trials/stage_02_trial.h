#pragma once

#include "session/timer.h"
#include "session/trial.h"
#include "session/trials/utils/reward_retrieval.h"

// Training stage 02: a same-hemisphere cue is shown on a random display. A press of either lever within the reaction
// window turns the cue off and starts a reward retrieval. No press within the reaction window is an error.
class Stage02Trial final : public Trial {
public:
    void begin(TrialContext& context) override;
    void update(TrialContext& context) override;

private:
    enum class Phase { Response, Reward };

    Phase phase_ = Phase::Response;
    Clock::time_point cueAt_;
    Timer timer_;
    RewardRetrieval reward_;
};
