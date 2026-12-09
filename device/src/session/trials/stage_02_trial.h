#pragma once

#include "session/trials/lever_trial.h"

// Training stage 02: a press of either lever after the same-hemisphere cue is rewarded
class Stage02Trial final : public LeverTrial {
public:
    Stage02Trial() : LeverTrial(RewardedLever::Either, Cues::SameHemisphere) {}
};
