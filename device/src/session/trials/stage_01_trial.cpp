#include "session/trials/stage_01_trial.h"

#include "session/trials/utils/cue.h"

void Stage01Trial::begin(TrialContext& context) {
    Cue::random(context, false).show(context);
    context.enterState("response");
    context.goCue();
    reward_.start(context, limit(context.parameters().reaction_window_ms));
}

void Stage01Trial::update(TrialContext& context) {
    switch (reward_.update(context)) {
        case RewardRetrieval::Result::Waiting:
            break;
        case RewardRetrieval::Result::Licked:
            // The lick accepted this frame
            context.respond(*context.pressedAt(Input::NosePoke));
            context.clearDisplays();
            context.rewardFeedback();
            break;
        case RewardRetrieval::Result::Expired:
            context.clearDisplays();
            context.errorFeedback();
            break;
    }
    if (reward_.done(context)) {
        context.complete();
    }
}
