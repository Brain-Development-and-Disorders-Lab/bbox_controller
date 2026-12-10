// Measures plotted in the Statistics dialog, computed from the device's raw `trial_record` messages.
// Only training trials are plotted. A trial is correct when `feedbackType` is 1 and an error otherwise.
// Trial times are seconds from session start, and `events` seconds from trial start. Reaction times and raster times
// are seconds from stimulus onset (`stimOn_times`).

import { TrialRecord, TrialRow } from "../../types";

type CueSide = TrialRow["cueSide"];

// One trial's value, `trial` counting training trials from 1
export type TrialPoint = { trial: number; value: number; cueSide: CueSide };

// One raster row: event times in seconds from stimulus onset, `trial` counting training trials from 1
export type RasterRow = { trial: number; times: number[] };

// Training trials sorted by trial number
export const trainingTrials = (records: TrialRecord[]): TrialRecord[] =>
  records.filter((record) => record.trial.trialType === "training").sort((a, b) => a.trial.trialNum - b.trial.trialNum);

const isCorrect = (trial: TrialRow) => trial.feedbackType === 1;

// Seconds from stimulus onset to the response, `null` without both
const reactionTime = (trial: TrialRow): number | null =>
  trial.response_times !== null && trial.stimOn_times !== null ? trial.response_times - trial.stimOn_times : null;

// Accuracy over every training trial up to and including each one
export const runningAccuracy = (trials: TrialRecord[]): TrialPoint[] => {
  let correct = 0;
  return trials.map(({ trial }, index) => {
    if (isCorrect(trial)) correct++;
    return { trial: index + 1, value: correct / (index + 1), cueSide: trial.cueSide };
  });
};

// Trials without a reaction time have no point
export const reactionTimes = (trials: TrialRecord[]): TrialPoint[] =>
  trials
    .map(({ trial }, index) => ({ trial: index + 1, value: reactionTime(trial), cueSide: trial.cueSide }))
    .filter((point): point is TrialPoint => point.value !== null);

// Mean of `value` over the trials with the given cue side, or all trials. `null` values are skipped, and `null` if none remain.
const average = (trials: TrialRecord[], value: (trial: TrialRow) => number | null, side?: CueSide): number | null => {
  const values = trials
    .filter(({ trial }) => side === undefined || trial.cueSide === side)
    .map(({ trial }) => value(trial))
    .filter((result): result is number => result !== null);
  return values.length > 0 ? values.reduce((sum, result) => sum + result, 0) / values.length : null;
};

const cueAverages = (trials: TrialRecord[], value: (trial: TrialRow) => number | null) =>
  [average(trials, value), average(trials, value, "left"), average(trials, value, "right")];

export const averageAccuracy = (trials: TrialRecord[]) => cueAverages(trials, (trial) => (isCorrect(trial) ? 1 : 0));

export const averageReactionTime = (trials: TrialRecord[]) => cueAverages(trials, reactionTime);

// Times of the named event in each trial. A trial without stimulus onset has an empty row.
export const rasterRows = (trials: TrialRecord[], event: string): RasterRow[] =>
  trials.map(({ trial, events }, index) => {
    const onset = trial.stimOn_times;
    const times = onset === null ? [] : (events[event] ?? []).map((time) => trial.intervals_0 + time - onset);
    return { trial: index + 1, times };
  });

// The latest trial end, in seconds from its stimulus onset. 0 if no trial had a stimulus.
export const longestTrial = (trials: TrialRecord[]): number =>
  Math.max(0, ...trials.flatMap(({ trial }) => (trial.stimOn_times === null ? [] : [trial.intervals_1 - trial.stimOn_times])));
