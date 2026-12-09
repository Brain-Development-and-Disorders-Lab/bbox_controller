#include "session/trials/stage_02_trial.h"

#include "session/trials/utils/cue.h"
#include "session/trials/utils/lever_press.h"

void Stage02Trial::begin(TrialContext& context) {
    Cue::random(context, false).show(context);
    context.enterState("response");
    cueAt_ = context.goCue();
    timer_.start(limit(context.parameters().reaction_window_ms));
}

void Stage02Trial::update(TrialContext& context) {
    switch (phase_) {
        case Phase::Response:
            // Either lever is rewarded
            if (const auto press = leverPressSince(context, cueAt_)) {
                context.respond(press->time, press->choice);
                context.clearDisplays();
                context.rewardFeedback();
                context.enterState("reward_retrieval");
                reward_.start(context, limit(context.parameters().reward_retrieval_ms));
                phase_ = Phase::Reward;
            } else if (timer_.expired()) {
                context.clearDisplays();
                context.errorFeedback();
                context.complete();
            }
            break;

        case Phase::Reward:
            reward_.update(context);
            if (reward_.done(context)) {
                context.complete();
            }
            break;
    }
}
