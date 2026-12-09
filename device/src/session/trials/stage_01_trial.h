#pragma once

#include "session/trial.h"
#include "session/trials/utils/reward_retrieval.h"

// Training stage 01: a same-hemisphere cue is shown on a random display, the port light turns on, and water is
// delivered. The cue and port light turn off at the first lick or when the reaction window ends. A lick within the
// reaction window is correct.
class Stage01Trial final : public Trial {
public:
    void begin(TrialContext& context) override;
    void update(TrialContext& context) override;

private:
    RewardRetrieval reward_;
};
