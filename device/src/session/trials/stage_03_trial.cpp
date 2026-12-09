#include "session/trials/stage_03_trial.h"

#include "session/trials/utils/lever_press.h"

void Stage03Trial::fail(TrialContext& context) {
    context.clearDisplays();
    context.errorFeedback();
    context.complete();
}

void Stage03Trial::begin(TrialContext& context) {
    cue_ = Cue::random(context, false);
    cue_.show(context);
    context.setCorrectChoice(cue_.correctChoice());
    context.enterState("response");
    cueAt_ = context.goCue();
    timer_.start(limit(context.parameters().reaction_window_ms));
}

void Stage03Trial::update(TrialContext& context) {
    switch (phase_) {
        case Phase::Response:
            // Only the cue's correct lever is rewarded
            if (const auto press = leverPressSince(context, cueAt_)) {
                context.respond(press->time, press->choice);
                if (press->choice != cue_.correctChoice()) {
                    fail(context);
                    break;
                }
                context.clearDisplays();
                context.rewardFeedback();
                context.enterState("reward_retrieval");
                reward_.start(context, limit(context.parameters().reward_retrieval_ms));
                phase_ = Phase::Reward;
            } else if (timer_.expired()) {
                fail(context);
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
