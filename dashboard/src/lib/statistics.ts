// Measures plotted in the Statistics dialog, computed from the device's raw `trial_record` messages.
// Only training trials are plotted. A trial is correct when `feedbackType` is 1 and an error otherwise. The rasters also
// include the interval trial that directly follows a training trial, if the timeline has one.
// Trial times are seconds from session start, and `events` seconds from trial start. Reaction times and raster times
// are seconds from stimulus onset (`stimOn_times`).

import { TrialRecord, TrialRow } from "../../types";

type CueSide = TrialRow["cueSide"];

// One trial's value, `trial` counting training trials from 1
export type TrialPoint = { trial: number; value: number; cueSide: CueSide };

// A training trial and the interval trial directly after it, `null` if the next trial is not an interval or has not
// finished yet
export type RasterTrial = { training: TrialRecord; interval: TrialRecord | null };

// One raster row: event times in seconds from stimulus onset, `trial` counting training trials from 1
export type RasterRow = { trial: number; times: number[] };

// A span of time in a raster row, in seconds from the training trial's stimulus onset
export type RasterBand = { trial: number; start: number; end: number };

// Training trials sorted by trial number
export const trainingTrials = (records: TrialRecord[]): TrialRecord[] =>
  records.filter((record) => record.trial.trialType === "training").sort((a, b) => a.trial.trialNum - b.trial.trialNum);

const isCorrect = (trial: TrialRow) => trial.feedbackType === 1;

// Seconds from stimulus onset to the response, `null` without both
const reactionTime = (trial: TrialRow): number | null =>
  trial.response_times !== null && trial.stimOn_times !== null ? trial.response_times - trial.stimOn_times : null;

// Accuracy over the latest `window` training trials up to and including each one, fewer at the start of the session
export const rollingAccuracy = (trials: TrialRecord[], window: number): TrialPoint[] =>
  trials.map(({ trial }, index) => {
    const recent = trials.slice(Math.max(0, index + 1 - window), index + 1);
    const correct = recent.filter((record) => isCorrect(record.trial)).length;
    return { trial: index + 1, value: correct / recent.length, cueSide: trial.cueSide };
  });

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

// Each training trial, sorted by trial number, with the interval trial numbered directly after it
export const rasterTrials = (records: TrialRecord[]): RasterTrial[] => {
  const byNumber = new Map(records.map((record) => [record.trial.trialNum, record]));
  return trainingTrials(records).map((training) => {
    const next = byNumber.get(training.trial.trialNum + 1);
    return { training, interval: next?.trial.trialType === "interval" ? next : null };
  });
};

// ----- Outcomes -----

// Every training trial has one outcome. A rewarded trial is correct, even if the session ended during it, matching
// the accuracy plots. Other trials are interrupted if the session ended during them, a wrong choice if a lever was
// chosen, and no response otherwise (no-go or timeout).
export const OUTCOMES = ["correct", "wrongChoice", "noResponse", "interrupted"] as const;
export type Outcome = (typeof OUTCOMES)[number];

export const outcome = (trial: TrialRow): Outcome => {
  if (isCorrect(trial)) return "correct";
  if (trial.interrupted) return "interrupted";
  if (trial.choice === -1 || trial.choice === 1) return "wrongChoice";
  return "noResponse";
};

// The number of trials with each outcome, for every trial, left-cue trials, and right-cue trials
export const outcomeCounts = (trials: TrialRecord[]): Record<Outcome, number[]> => {
  const count = (result: Outcome, side?: CueSide) =>
    trials.filter(({ trial }) => outcome(trial) === result && (side === undefined || trial.cueSide === side)).length;
  return Object.fromEntries(OUTCOMES.map((result) => [result, [count(result), count(result, "left"), count(result, "right")]])) as Record<Outcome, number[]>;
};

// ----- Trial rate and rewards -----

// A value at a time in minutes from session start
export type TimePoint = { minutes: number; value: number };

// At the end of each training trial, the training trials per minute that ended in the last `windowMin` minutes, or
// since session start if that is shorter
export const trialRate = (trials: TrialRecord[], windowMin: number): TimePoint[] => {
  const ends = trials.map(({ trial }) => trial.intervals_1 / 60).sort((a, b) => a - b);
  return ends.map((end) => {
    const span = Math.min(windowMin, end);
    const count = ends.filter((other) => other <= end && other > end - span).length;
    return { minutes: end, value: span > 0 ? count / span : 0 };
  });
};

// Trials of any type in which water was delivered as a reward
const rewardedTrials = (records: TrialRecord[]) =>
  records.filter(({ trial }) => trial.rewardValveTime > 0).sort((a, b) => a.trial.trialNum - b.trial.trialNum);

// The running number of rewarded trials, starting from 0 at session start, with a point at the end of each
export const cumulativeRewards = (records: TrialRecord[]): TimePoint[] => [
  { minutes: 0, value: 0 },
  ...rewardedTrials(records).map(({ trial }, index) => ({ minutes: trial.intervals_1 / 60, value: index + 1 })),
];

export const rewardCount = (records: TrialRecord[]): number => rewardedTrials(records).length;

// Seconds the water valve was opened for rewards over the session
export const totalRewardValveTime = (records: TrialRecord[]): number =>
  records.reduce((sum, { trial }) => sum + trial.rewardValveTime, 0);

// ----- Rasters -----

// Times of the named event in each training trial and its interval. A trial without stimulus onset has an empty row.
export const rasterRows = (trials: RasterTrial[], event: string): RasterRow[] =>
  trials.map(({ training, interval }, index) => {
    const onset = training.trial.stimOn_times;
    if (onset === null) return { trial: index + 1, times: [] };
    const times = [training, ...(interval ? [interval] : [])].flatMap(({ trial, events }) =>
      (events[event] ?? []).map((time) => trial.intervals_0 + time - onset));
    return { trial: index + 1, times };
  });

// Each entry into the training trial's `reward_retrieval` state, in rows with a stimulus onset. The state runs from
// water delivery until the trial ends, after the first lick or the time limit and once the water valve has closed.
export const rewardRetrievalBands = (trials: RasterTrial[]): RasterBand[] =>
  trials.flatMap(({ training }, index) => {
    const onset = training.trial.stimOn_times;
    if (onset === null) return [];
    const start = training.trial.intervals_0 - onset;
    return (training.states.reward_retrieval ?? []).map(([from, to]) => ({ trial: index + 1, start: start + from, end: start + to }));
  });

// The interval of each row that has one and a stimulus onset
export const intervalBands = (trials: RasterTrial[]): RasterBand[] =>
  trials.flatMap(({ training, interval }, index) => {
    const onset = training.trial.stimOn_times;
    if (onset === null || interval === null) return [];
    return [{ trial: index + 1, start: interval.trial.intervals_0 - onset, end: interval.trial.intervals_1 - onset }];
  });

// The latest end of a training trial or its interval, in seconds from its stimulus onset. 0 if no trial had a stimulus.
export const longestTrial = (trials: RasterTrial[]): number =>
  Math.max(0, ...trials.flatMap(({ training, interval }) => {
    const onset = training.trial.stimOn_times;
    return onset === null ? [] : [(interval ?? training).trial.intervals_1 - onset];
  }));
