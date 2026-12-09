#pragma once

#include "session/trials/lever_trial.h"

// Training stage 04: a press of the correct lever after a same- or opposite-hemisphere cue is rewarded
class Stage04Trial final : public LeverTrial {
public:
    Stage04Trial() : LeverTrial(RewardedLever::Correct, Cues::EitherHemisphere) {}
};
