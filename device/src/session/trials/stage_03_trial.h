#pragma once

#include "session/trials/lever_trial.h"

// Training stage 03: a press of the correct lever after the same-hemisphere cue is rewarded
class Stage03Trial final : public LeverTrial {
public:
    Stage03Trial() : LeverTrial(RewardedLever::Correct, Cues::SameHemisphere) {}
};
