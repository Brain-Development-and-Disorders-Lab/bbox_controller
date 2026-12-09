#include "session/trials/stage_04_trial.h"

#include "session/trials/utils/lever_press.h"

void Stage04Trial::fail(TrialContext& context) {
    context.clearDisplays();
    context.errorFeedback();
    context.complete();
}

void Stage04Trial::begin(TrialContext& context) {
    // Same- or opposite-hemisphere cue, with the other hemisphere's grating on the other display
    cue_ = Cue::random(context, true);
    cue_.showWithOther(context);
    context.setCorrectChoice(cue_.correctChoice());
    context.enterState("response");
    cueAt_ = context.goCue();
    timer_.start(limit(context.parameters().reaction_window_ms));
}

void Stage04Trial::update(TrialContext& context) {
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
