#pragma once

#include "session/trial_context.h"

// A grating shown on one display at stimulation onset. A same-hemisphere cue (vertical bars) is rewarded at the lever
// on its display's side, an opposite-hemisphere cue (horizontal bars) at the lever on the other side.
struct Cue {
    enum class Hemisphere { Same, Opposite };

    DisplaySide side = DisplaySide::Left;
    Hemisphere hemisphere = Hemisphere::Same;

    /// A cue on a random display, same-hemisphere or, if `includeOpposite`, either hemisphere with equal probability
    static Cue random(TrialContext& context, bool includeOpposite);

    /// Shows the cue's grating on its display and records the cue
    void show(TrialContext& context) const;

    /// Shows the cue's grating on its display and the other hemisphere's grating on the other display. The vertical bars
    /// are on the correct lever's side.
    void showWithOther(TrialContext& context) const;

    /// The lever press rewarded for this cue
    Choice correctChoice() const;
};
