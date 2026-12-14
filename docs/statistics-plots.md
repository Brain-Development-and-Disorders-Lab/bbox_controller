# Statistics Plots

What each plot in the dashboard's *Statistics* dialog shows, and how it is calculated.

## Overview

Click *Statistics* under *Session Statistics* in the device tab. It is enabled once the device has reported a session, and the plots update as each trial ends.

The plots show the device's current or last session. They are kept if the dashboard disconnects, and filled in again when it reconnects, as the device resends the session's trials. They are replaced when the device starts a new session. Earlier sessions cannot be opened in the dashboard. Their data is in the [synced files](data.md). The screenshots below show an example session with the *Stage 04* preset.

<img src="images/dashboard/statistics.png" width="800" alt="The Statistics dialog with all eight plots for a 60-trial example session.">

The row above the plots shows:

* *Trials*: the number of training trials plotted. This includes a trial cut short by the session ending, which the device's `NTRIALS` count leaves out (see [Task Settings](data.md#task-settings)).
* *Rewards*: the number of trials in which water was delivered, and *Valve Time Requested*: the total valve opening time of those rewards.
* *Event plots, latest trials*: how many of the latest trials the *Lick Events* and *Lever Press Events* plots show: 5, 10 (the default), 20, or all.
* *Running* while the device is connected and running the session, otherwise *Stopped*.

*Save Plot* saves a plot as shown, as a PNG named `<subject>_<date>_<number>_<plot>.png`.

## Definitions

The plots use these definitions:

| Term | Meaning |
| --- | --- |
| Trial | A training trial, numbered from 1 in the order it ran. Inter-trial intervals are not counted, except in the reward count and the event plots. |
| Correct | The trial was rewarded. Every other trial is an error, including one with no response and one cut short by the session ending. |
| Stimulus side | The display the stimulus was shown on. Blue marks left-stimulus trials and orange right-stimulus trials. Trials without a stimulus appear only in the *Overall* values. |
| Reaction time | Seconds from trial onset to the response: the lever press, or the lick when the correct response is *None*. A trial without a response has no reaction time and is left out of the reaction time plots. The data files' `response_time` is measured from the go cue instead (see [Values and Timebase](data.md#values-and-timebase)). |
| Lick | A break of the port's nose poke beam |

## Accuracy by Trial

<img src="images/dashboard/statistics-accuracy.png" width="530" alt="Accuracy by Trial: a grey line of cumulative accuracy with dots colored by stimulus side, and a violet line of accuracy over the last 20 trials.">

The grey line is the accuracy over every trial so far: correct trials divided by trials, up to and including each trial. Each dot is colored by that trial's stimulus side. The violet line is the accuracy over the latest 20 trials, or fewer at the start of the session.

## Averaged Accuracy

<img src="images/dashboard/statistics-accuracy-average.png" width="530" alt="Averaged Accuracy: bars for Overall, Left Stimulus, and Right Stimulus.">

Correct trials divided by trials, for every trial, left-stimulus trials, and right-stimulus trials.

## Reaction Time by Trial

<img src="images/dashboard/statistics-reaction-time.png" width="530" alt="Reaction Time by Trial: each trial's reaction time as a dot colored by stimulus side, joined by a grey line.">

Each trial's reaction time, with dots colored by stimulus side. Trials without a response have no point.

## Averaged Reaction Time

<img src="images/dashboard/statistics-reaction-time-average.png" width="530" alt="Averaged Reaction Time: bars for Overall, Left Stimulus, and Right Stimulus.">

The mean reaction time for every trial, left-stimulus trials, and right-stimulus trials.

## Trial Outcomes

<img src="images/dashboard/statistics-outcomes.png" width="530" alt="Trial Outcomes: stacked bars of Correct, Wrong Choice, No Response, and Interrupted trials for Overall, Left Stimulus, and Right Stimulus.">

The number of trials with each outcome, stacked, for every trial and for each stimulus side. Each trial has the first outcome that applies:

1. *Correct*: the trial was rewarded.
2. *Interrupted*: the session ended during the trial.
3. *Wrong Choice*: a lever was pressed that was not rewarded.
4. *No Response*: no lever was pressed in time, or no lick came in time when the correct response is *None*.

## Trial Rate and Rewards

<img src="images/dashboard/statistics-trial-rate-rewards.png" width="530" alt="Trial Rate and Rewards: trials per minute over the last 5 minutes on the left axis, and the running number of rewards on the right axis, against session time in minutes.">

Plotted against minutes from the start of the session:

* *Trials per Minute (last 5 min)*: at the end of each trial, the number of trials that ended in the last 5 minutes, divided by 5. Before 5 minutes have passed, it divides by the time since the session started, so the first few values vary widely.
* *Rewards*: the running number of rewarded trials, on the right axis.

## Lick Events and Lever Press Events

<img src="images/dashboard/statistics-lick-events.png" width="530" alt="Lick Events: one row per trial with black ticks for licks, a dashed line at trial onset, turquoise reward retrieval periods, and grey inter-trial intervals.">

<img src="images/dashboard/statistics-lever-press-events.png" width="530" alt="Lever Press Events: one row per trial with blue ticks for left lever presses and orange ticks for right lever presses, with the same shading as Lick Events.">

One row per trial, the earliest at the top. Each tick is the start of a lick (black), a left lever press (blue), or a right lever press (orange), in seconds from trial onset, shown by the dashed line. Events during the inter-trial interval after a trial are shown in that trial's row.

* Turquoise shading is the reward retrieval period. It runs from water delivery until the lick or the end of the retrieval window, or until the water valve closes if that is later.
* Grey shading is the inter-trial interval.
* The time axis runs from 0.5 s before onset to the end of the longest trial shown, including its interval.

The trial record fields each measure uses are listed in [Dashboard Architecture](dashboard-architecture.md#statistics).
