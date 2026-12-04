#pragma once

#include <optional>

#include "session/timer.h"
#include "timing.h"
#include "session/trial.h"

// Training stage 01: after a random inter-trial interval both lever lights turn on (the go cue), and a press of either
// lever that began after the cue switches them off and delivers water
class Stage01Trial final : public Trial {
public:
    void begin(TrialContext& context) override;
    void update(TrialContext& context) override;

private:
    enum class Phase { Iti, Response, Reward };

    /// When the lever's press accepted this frame began, empty if there was none or it began before the go cue
    std::optional<Clock::time_point> pressAfterCue(const TrialContext& context, Input lever) const;

    Phase phase_ = Phase::Iti;
    Timer timer_;
    Clock::time_point cueAt_;
};
