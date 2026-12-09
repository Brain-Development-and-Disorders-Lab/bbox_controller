#include "session/trials/interval_trial.h"

void IntervalTrial::begin(TrialContext& context) {
    context.enterState("interval");
    timer_.start(Milliseconds(context.parameters().inter_trial_interval_ms));
}

void IntervalTrial::update(TrialContext& context) {
    if (timer_.expired()) {
        context.complete();
    }
}
