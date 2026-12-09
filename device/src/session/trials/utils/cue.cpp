#include "session/trials/utils/cue.h"

Cue Cue::random(TrialContext& context, bool includeOpposite) {
    Cue cue;
    cue.side = context.coinFlip() ? DisplaySide::Left : DisplaySide::Right;
    cue.hemisphere = includeOpposite && context.coinFlip() ? Hemisphere::Opposite : Hemisphere::Same;
    return cue;
}

namespace {

Grating gratingFor(Cue::Hemisphere hemisphere) {
    Grating grating;
    if (hemisphere == Cue::Hemisphere::Opposite) {
        grating.orientation = Orientation::Horizontal;
        grating.direction = Direction::Up;
    }
    return grating;
}

}  // namespace

void Cue::show(TrialContext& context) const {
    context.showGrating(side, gratingFor(hemisphere));
    context.recordCue(side, hemisphere == Hemisphere::Same ? "same" : "opposite");
}

void Cue::showWithOther(TrialContext& context) const {
    show(context);
    const DisplaySide otherSide = side == DisplaySide::Left ? DisplaySide::Right : DisplaySide::Left;
    const Hemisphere otherHemisphere = hemisphere == Hemisphere::Same ? Hemisphere::Opposite : Hemisphere::Same;
    context.showGrating(otherSide, gratingFor(otherHemisphere));
}

Choice Cue::correctChoice() const {
    const bool left = (side == DisplaySide::Left) == (hemisphere == Hemisphere::Same);
    return left ? Choice::Left : Choice::Right;
}
