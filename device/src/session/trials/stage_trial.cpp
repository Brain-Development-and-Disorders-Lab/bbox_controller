#include "session/trials/stage_trial.h"

#include <optional>

namespace {
    void setOutputs(TrialContext& context, const PhaseOutputs& outputs) {
        context.setOutput(Output::LeftLeverLight, outputs.leverLights);
        context.setOutput(Output::RightLeverLight, outputs.leverLights);
        context.setOutput(Output::NoseLight, outputs.portLight);
    }

    // A lever press and the choice it makes
    struct LeverPress {
        Choice choice;
        Clock::time_point time;  // When the press began
    };

    /// The lever press accepted this frame that began at or after `since`, the earlier one if both levers were
    /// pressed. Excludes a press that began before `since` and was accepted after it.
    std::optional<LeverPress> leverPressSince(const TrialContext& context, Clock::time_point since) {
        const auto after = [&](Input lever) {
            const auto time = context.pressedAt(lever);
            return time && *time >= since ? time : std::nullopt;
        };
        const auto left = after(Input::LeftLever);
        const auto right = after(Input::RightLever);
        if (left && (!right || *left <= *right)) {
            return LeverPress{Choice::Left, *left};
        }
        if (right) {
            return LeverPress{Choice::Right, *right};
        }
        return std::nullopt;
    }
}

void StageTrial::begin(TrialContext& context) {
    const StageResponse& response = context.stage().response;
    showStimulus(context);
    if (requiredChoice_) {
        context.setCorrectChoice(*requiredChoice_);
    }
    goCueAt_ = context.goCue();
    if (response.accept == StageResponse::Accept::None) {
        startReward(context);
        return;
    }

    context.enterState("response");
    setOutputs(context, response.outputs);
    timer_.start(limit(response.responseWindowMs));
}

void StageTrial::update(TrialContext& context) {
    switch (phase_) {
        case Phase::Response:
            updateResponse(context);
            break;
        case Phase::Reward:
            updateReward(context);
            break;
        case Phase::ErrorTimeout:
            if (timer_.expired()) {
                end(context);
            }
            break;
        case Phase::Done:
            break;
    }

    // Water delivered at onset can still be flowing after a missed lick
    if (phase_ == Phase::Done && !context.pulsing(Output::WaterValve)) {
        context.complete();
    }
}

void StageTrial::showStimulus(TrialContext& context) {
    isHorizontal_ = false;
    const Stage& stage = context.stage();
    if (stage.stimulus == StageStimulus::None) {
        return;
    }

    stimulusSide_ = context.coinFlip() ? DisplaySide::Left : DisplaySide::Right;
    if (stage.stimulus == StageStimulus::VerticalAndHorizontal && context.coinFlip()) {
        // Horizontal grating on the stimulus side; correct lever is on the opposite side
        Grating horizontal;
        horizontal.orientation = Orientation::Horizontal;
        horizontal.direction = Direction::Up;
        context.showGrating(stimulusSide_, horizontal);
        isHorizontal_ = true;
    } else {
        // Vertical grating on the stimulus side; correct lever is on the same side
        context.showGrating(stimulusSide_, Grating{});
    }
    context.recordStimulusSide(stimulusSide_);
    stimulusShown_ = true;
    if (stage.response.accept == StageResponse::Accept::CorrectLever) {
        requiredChoice_ = correctChoice();
    }
}

void StageTrial::hideStimulus(TrialContext& context) {
    if (stimulusShown_) {
        context.clearDisplays();
        stimulusShown_ = false;
    }
}

void StageTrial::updateResponse(TrialContext& context) {
    const auto press = leverPressSince(context, goCueAt_);
    if (!press) {
        if (timer_.expired()) {
            fail(context);
        }
        return;
    }

    context.respond(press->time, press->choice);
    if (requiredChoice_ && press->choice != *requiredChoice_) {
        fail(context);
        return;
    }
    if (!context.stage().reward.keepStimulus) {
        hideStimulus(context);
    }
    context.rewardFeedback();
    startReward(context);
}

void StageTrial::startReward(TrialContext& context) {
    const StageReward& reward = context.stage().reward;
    context.enterState("reward_retrieval");
    setOutputs(context, reward.outputs);
    context.deliverWater();
    rewardAt_ = Clock::now();
    timer_.start(limit(reward.retrievalMs));
    phase_ = Phase::Reward;
}

void StageTrial::updateReward(TrialContext& context) {
    // A lick is a nose poke that began after the reward
    std::optional<Clock::time_point> lick = context.pressedAt(Input::NosePoke);
    if (lick && *lick < rewardAt_) {
        lick.reset();
    }
    if (!lick && !timer_.expired()) {
        return;
    }
    if (lick) {
        context.rewardLick(*lick);
    }

    // Without a response phase, the lick is the response
    if (context.stage().response.accept == StageResponse::Accept::None) {
        if (!lick) {
            fail(context);
            return;
        }
        context.respond(*lick);
        hideStimulus(context);
        context.rewardFeedback();
    }
    end(context);
}

void StageTrial::fail(TrialContext& context) {
    hideStimulus(context);
    context.errorFeedback();

    const StageErrorTimeout& timeout = context.stage().errorTimeout;
    if (!timeout.enabled) {
        end(context);
        return;
    }
    setOutputs(context, {});
    context.enterState("error_timeout");
    timer_.start(Milliseconds(timeout.durationMs));
    phase_ = Phase::ErrorTimeout;
}

void StageTrial::end(TrialContext& context) {
    hideStimulus(context);
    setOutputs(context, {});
    phase_ = Phase::Done;
}

std::optional<Choice> biasCorrection(const StageBiasCorrection& correction, int leftPresses, int rightPresses) {
    if (!correction.enabled) {
        return std::nullopt;
    }
    const bool left = leftPresses >= correction.maxPresses;
    const bool right = rightPresses >= correction.maxPresses;
    if (left == right) {
        return std::nullopt;
    }
    return left ? Choice::Right : Choice::Left;
}
