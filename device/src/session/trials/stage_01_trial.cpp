#include "session/trials/stage_01_trial.h"

std::optional<Clock::time_point> Stage01Trial::pressAfterCue(const TrialContext& context, Input lever) const {
    const auto time = context.pressedAt(lever);
    if (time && *time >= cueAt_) {
        return time;
    }
    return std::nullopt;
}

void Stage01Trial::begin(TrialContext& context) {
    const Parameters& parameters = context.parameters();
    phase_ = Phase::Iti;
    context.enterState("iti");
    timer_.start(context.randomDuration(parameters.iti_minimum_ms, parameters.iti_maximum_ms));
}

void Stage01Trial::update(TrialContext& context) {
    switch (phase_) {
        case Phase::Iti:
            // Presses during the ITI are recorded but otherwise ignored
            if (timer_.expired()) {
                context.setOutput(Output::LeftLeverLight, true);
                context.setOutput(Output::RightLeverLight, true);
                context.enterState("response");
                cueAt_ = context.goCue();
                phase_ = Phase::Response;
            }
            break;

        case Phase::Response: {
            // A press is accepted once it has lasted the debounce period, so one that began in the last moments of
            // the ITI is only seen after the cue. It began before the cue, so it is not a response.
            const auto left = pressAfterCue(context, Input::LeftLever);
            const auto right = pressAfterCue(context, Input::RightLever);
            if (left || right) {
                // If both levers were pressed since the last frame, the earlier press is the response
                const bool leftFirst = left && (!right || *left <= *right);
                context.respond(leftFirst ? Choice::Left : Choice::Right, leftFirst ? left : right);
                context.setOutput(Output::LeftLeverLight, false);
                context.setOutput(Output::RightLeverLight, false);
                context.enterState("reward");
                context.deliverWater();
                phase_ = Phase::Reward;
            }
            break;
        }

        case Phase::Reward:
            // Finish once the valve has closed, so the full reward is delivered
            if (!context.waterFlowing()) {
                context.complete();
            }
            break;
    }
}
