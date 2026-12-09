#include "session/trials/utils/lever_press.h"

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
