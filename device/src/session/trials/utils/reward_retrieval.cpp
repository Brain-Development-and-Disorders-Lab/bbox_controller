#include "session/trials/utils/reward_retrieval.h"

void RewardRetrieval::start(TrialContext& context, std::optional<Milliseconds> limit) {
    context.setOutput(Output::NoseLight, true);
    context.deliverWater();
    waiting_ = true;
    startedAt_ = Clock::now();
    timer_.start(limit);
}

RewardRetrieval::Result RewardRetrieval::update(TrialContext& context) {
    if (!waiting_) {
        return Result::Waiting;
    }

    // A lick is a nose poke that began after the reward
    const auto lick = context.pressedAt(Input::NosePoke);
    const bool licked = lick && *lick >= startedAt_;
    if (!licked && !timer_.expired()) {
        return Result::Waiting;
    }
    if (licked) {
        context.rewardLick(*lick);
    }
    context.setOutput(Output::NoseLight, false);
    waiting_ = false;
    return licked ? Result::Licked : Result::Expired;
}

bool RewardRetrieval::done(const TrialContext& context) const {
    return !waiting_ && !context.pulsing(Output::WaterValve);
}
