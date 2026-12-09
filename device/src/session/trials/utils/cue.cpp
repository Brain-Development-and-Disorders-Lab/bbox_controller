#include "session/trials/utils/cue.h"

Cue Cue::random(TrialContext& context, bool includeOpposite) {
    Cue cue;
    cue.side = context.coinFlip() ? DisplaySide::Left : DisplaySide::Right;
    cue.hemisphere = includeOpposite && context.coinFlip() ? Hemisphere::Opposite : Hemisphere::Same;
    return cue;
}

void Cue::show(TrialContext& context) const {
    Grating grating;
    if (hemisphere == Hemisphere::Opposite) {
        grating.orientation = Orientation::Horizontal;
        grating.direction = Direction::Up;
    }
    context.showGrating(side, grating);
}

Choice Cue::correctChoice() const {
    const bool left = (side == DisplaySide::Left) == (hemisphere == Hemisphere::Same);
    return left ? Choice::Left : Choice::Right;
}
