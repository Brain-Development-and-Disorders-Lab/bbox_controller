#include "session/trials/lever_trial.h"

std::optional<std::pair<Choice, Clock::time_point>> LeverTrial::pressAfterCue(const TrialContext& context) const {
    // A press is accepted once it has lasted the debounce period. A press that began shortly before the cue can be
    // accepted after it, and is excluded here.
    const auto after = [&](Input lever) {
        const auto time = context.pressedAt(lever);
        return time && *time >= cueAt_ ? time : std::nullopt;
    };
    const auto left = after(Input::LeftLever);
    const auto right = after(Input::RightLever);
    if (left && (!right || *left <= *right)) {
        return std::pair{Choice::Left, *left};
    }
    if (right) {
        return std::pair{Choice::Right, *right};
    }
    return std::nullopt;
}

void LeverTrial::fail(TrialContext& context) {
    context.clearDisplays();
    context.errorFeedback();
    context.complete();
}

void LeverTrial::begin(TrialContext& context) {
    cue_ = Cue::random(context, cues_ == Cues::EitherHemisphere);
    cue_.show(context);
    context.enterState("response");
    cueAt_ = context.goCue();
    timer_.start(limit(context.parameters().reaction_window_ms));
    phase_ = Phase::Response;
}

void LeverTrial::update(TrialContext& context) {
    switch (phase_) {
        case Phase::Response:
            if (const auto press = pressAfterCue(context)) {
                const auto [choice, time] = *press;
                context.respond(time, choice);
                if (rewardedLever_ == RewardedLever::Correct && choice != cue_.correctChoice()) {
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
