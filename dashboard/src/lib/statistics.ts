// Measures plotted in the Statistics dialog, computed from the device's raw `trial_record` messages.
// Accuracy, reaction time, outcomes, and trial rate use training trials only. Reward measures use trials of any type. A
// trial is correct when `feedbackType` is 1 and an error otherwise. The rasters also include the interval trial that
// follows each training trial.
// Trial times are seconds from session start, and `events` seconds from trial start. Reaction times and raster times
// are seconds from stimulus onset (`stimOn_times`).

import { TrialRecord, TrialRow } from "../../types";

type StimSide = TrialRow["stimSide"];

// One trial's value, `trial` counting training trials from 1
export type TrialPoint = { trial: number; value: number; stimSide: StimSide };

// A training trial, `number` counting training trials from 1, and the interval trial directly after it, `null` if the
// next trial is not an interval or has not finished yet
export type RasterTrial = { number: number; training: TrialRecord; interval: TrialRecord | null };

// A value for every trial, left-stimulus trials, and right-stimulus trials
export type BySide<Value> = { overall: Value; left: Value; right: Value };

// Computes a value for every trial (`side` undefined) and for each stimulus side
const bySide = <Value>(compute: (side?: StimSide) => Value): BySide<Value> =>
  ({ overall: compute(), left: compute("left"), right: compute("right") });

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

// Accuracy over the latest `size` training trials up to and including each one, fewer at the start of the session
export const rollingAccuracy = (trials: TrialRecord[], size: number): TrialPoint[] =>
  trials.map(({ trial }, index) => {
    const recent = trials.slice(Math.max(0, index + 1 - size), index + 1);
    const correct = recent.filter((record) => isCorrect(record.trial)).length;
    return { trial: index + 1, value: correct / recent.length, stimSide: trial.stimSide };
  });

// Accuracy over every training trial up to and including each one
export const runningAccuracy = (trials: TrialRecord[]): TrialPoint[] => {
  let correct = 0;
  return trials.map(({ trial }, index) => {
    if (isCorrect(trial)) correct++;
    return { trial: index + 1, value: correct / (index + 1), stimSide: trial.stimSide };
  });
};

// Trials without a reaction time have no point
export const reactionTimes = (trials: TrialRecord[]): TrialPoint[] =>
  trials
    .map(({ trial }, index) => ({ trial: index + 1, value: reactionTime(trial), stimSide: trial.stimSide }))
    .filter((point): point is TrialPoint => point.value !== null);

// Mean of `value` over the trials with the given stimulus side, or all trials. `null` values are skipped, and `null` if none remain.
const average = (trials: TrialRecord[], value: (trial: TrialRow) => number | null, side?: StimSide): number | null => {
  const values = trials
    .filter(({ trial }) => side === undefined || trial.stimSide === side)
    .map(({ trial }) => value(trial))
    .filter((result): result is number => result !== null);
  return values.length > 0 ? values.reduce((sum, result) => sum + result, 0) / values.length : null;
};

const sideAverages = (trials: TrialRecord[], value: (trial: TrialRow) => number | null): BySide<number | null> =>
  bySide((side) => average(trials, value, side));

export const averageAccuracy = (trials: TrialRecord[]) => sideAverages(trials, (trial) => (isCorrect(trial) ? 1 : 0));

export const averageReactionTime = (trials: TrialRecord[]) => sideAverages(trials, reactionTime);

// Each training trial, sorted by trial number, with the interval trial numbered directly after it
export const rasterTrials = (records: TrialRecord[]): RasterTrial[] => {
  const byNumber = new Map(records.map((record) => [record.trial.trialNum, record]));
  return trainingTrials(records).map((training, index) => {
    const next = byNumber.get(training.trial.trialNum + 1);
    return { number: index + 1, training, interval: next?.trial.trialType === "interval" ? next : null };
  });
};

// ----- Outcomes -----

// Every training trial has one outcome. A rewarded trial is correct, even if the session ended during it, matching
// the accuracy plots. Other trials are interrupted if the session ended during them, a wrong choice if a lever was
// chosen, and no response otherwise (no-go or timeout).
export const OUTCOMES = ["correct", "wrongChoice", "noResponse", "interrupted"] as const;
export type Outcome = (typeof OUTCOMES)[number];

const outcome = (trial: TrialRow): Outcome => {
  if (isCorrect(trial)) return "correct";
  if (trial.interrupted) return "interrupted";
  if (trial.choice === -1 || trial.choice === 1) return "wrongChoice";
  return "noResponse";
};

// The number of trials with each outcome
export const outcomeCounts = (trials: TrialRecord[]): Record<Outcome, BySide<number>> => {
  const count = (result: Outcome) =>
    bySide((side) => trials.filter(({ trial }) => outcome(trial) === result && (side === undefined || trial.stimSide === side)).length);
  return { correct: count("correct"), wrongChoice: count("wrongChoice"), noResponse: count("noResponse"), interrupted: count("interrupted") };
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
const rewardedTrials = (records: TrialRecord[]) => records.filter(({ trial }) => trial.rewardValveTime > 0);

// The running number of rewarded trials, starting from 0 at session start, with a point at the end of each
export const cumulativeRewards = (records: TrialRecord[]): TimePoint[] => [
  { minutes: 0, value: 0 },
  ...rewardedTrials(records)
    .sort((a, b) => a.trial.trialNum - b.trial.trialNum)
    .map(({ trial }, index) => ({ minutes: trial.intervals_1 / 60, value: index + 1 })),
];

export const rewardCount = (records: TrialRecord[]): number => rewardedTrials(records).length;

// Seconds the water valve was opened for rewards over the session
export const totalRewardValveTime = (records: TrialRecord[]): number =>
  records.reduce((sum, { trial }) => sum + trial.rewardValveTime, 0);

// ----- Rasters -----

// Times of the named event in each training trial and its interval. A trial without stimulus onset has an empty row.
export const rasterRows = (trials: RasterTrial[], event: string): RasterRow[] =>
  trials.map(({ number, training, interval }) => {
    const onset = training.trial.stimOn_times;
    if (onset === null) return { trial: number, times: [] };
    const times = [training, ...(interval ? [interval] : [])].flatMap(({ trial, events }) =>
      (events[event] ?? []).map((time) => trial.intervals_0 + time - onset));
    return { trial: number, times };
  });

// Each entry into the training trial's `reward_retrieval` state, in rows with a stimulus onset. The state runs from
// water delivery until the next state is entered, or until the trial ends. A trial ends after the first lick or the
// retrieval limit, once the water valve has closed.
export const rewardRetrievalBands = (trials: RasterTrial[]): RasterBand[] =>
  trials.flatMap(({ number, training }) => {
    const onset = training.trial.stimOn_times;
    if (onset === null) return [];
    const start = training.trial.intervals_0 - onset;
    return (training.states.reward_retrieval ?? []).map(([from, to]) => ({ trial: number, start: start + from, end: start + to }));
  });

// The interval of each row that has one and a stimulus onset
export const intervalBands = (trials: RasterTrial[]): RasterBand[] =>
  trials.flatMap(({ number, training, interval }) => {
    const onset = training.trial.stimOn_times;
    if (onset === null || interval === null) return [];
    return [{ trial: number, start: interval.trial.intervals_0 - onset, end: interval.trial.intervals_1 - onset }];
  });

// The latest end of a training trial or its interval, in seconds from its stimulus onset. 0 if no trial had a stimulus.
export const longestTrial = (trials: RasterTrial[]): number =>
  Math.max(0, ...trials.flatMap(({ training, interval }) => {
    const onset = training.trial.stimOn_times;
    return onset === null ? [] : [(interval ?? training).trial.intervals_1 - onset];
  }));
