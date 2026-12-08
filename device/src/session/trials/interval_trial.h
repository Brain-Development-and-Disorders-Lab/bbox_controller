#pragma once

#include "session/timer.h"
#include "session/trial.h"

// Waits for the timeline item's `duration_ms` with all outputs off and no gratings shown
class IntervalTrial final : public Trial {
public:
    void begin(TrialContext& context) override;
    void update(TrialContext& context) override;

private:
    Timer timer_;
};
