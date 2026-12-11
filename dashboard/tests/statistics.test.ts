// Raster rows, shaded periods, and reaction times are measured from trial onset, so every recorded event is plotted
// whatever the stage's settings. Times are exact in binary floating point.

import assert from "node:assert/strict";
import { test } from "node:test";

import type { TrialRecord, TrialRow } from "../types";
import { intervalBands, longestTrial, rasterRows, rasterTrials, reactionTimes, rewardRetrievalBands, trainingTrials } from "../src/lib/statistics.ts";

const record = (trial: Partial<TrialRow>, events: TrialRecord["events"] = {}, states: TrialRecord["states"] = {}): TrialRecord => ({
  trial: {
    trialNum: 0,
    trialType: "training",
    intervals_0: 0,
    intervals_1: 0,
    response_times: null,
    feedbackType: null,
    choice: null,
    stimSide: null,
    rewardValveTime: 0,
    interrupted: false,
    ...trial,
  },
  states,
  events,
});

test("no stimulus, reward at onset: licks, reward retrieval, interval, and reaction time", () => {
  const records = [
    record(
      { trialNum: 0, intervals_0: 10, intervals_1: 12, response_times: 11.5, feedbackType: 1, choice: 0, rewardValveTime: 0.05 },
      { nose_poke_on: [0.5, 1.5] },
      { reward_retrieval: [[0, 2]] },
    ),
    record({ trialNum: 1, trialType: "interval", intervals_0: 12, intervals_1: 14 }, { nose_poke_on: [0.25] }),
  ];
  const raster = rasterTrials(records);

  assert.deepEqual(rasterRows(raster, "nose_poke_on"), [{ trial: 1, times: [0.5, 1.5, 2.25] }]);
  assert.deepEqual(rewardRetrievalBands(raster), [{ trial: 1, start: 0, end: 2 }]);
  assert.deepEqual(intervalBands(raster), [{ trial: 1, start: 2, end: 4 }]);
  assert.equal(longestTrial(raster), 4);
  assert.deepEqual(reactionTimes(trainingTrials(records)), [{ trial: 1, value: 1.5, stimSide: null }]);
});

test("stimulus, wrong lever, error timeout: lever press, lick during the timeout, and reaction time", () => {
  const records = [
    record(
      { trialNum: 0, intervals_0: 20, intervals_1: 24, response_times: 20.75, feedbackType: -1, choice: 1, stimSide: "left" },
      { right_lever_on: [0.75], nose_poke_on: [2.5] },
      { response: [[0, 0.75]], error_timeout: [[0.75, 4]] },
    ),
  ];
  const raster = rasterTrials(records);

  assert.deepEqual(rasterRows(raster, "right_lever_on"), [{ trial: 1, times: [0.75] }]);
  assert.deepEqual(rasterRows(raster, "left_lever_on"), [{ trial: 1, times: [] }]);
  assert.deepEqual(rasterRows(raster, "nose_poke_on"), [{ trial: 1, times: [2.5] }]);
  assert.deepEqual(intervalBands(raster), []);
  assert.equal(longestTrial(raster), 4);
  assert.deepEqual(reactionTimes(trainingTrials(records)), [{ trial: 1, value: 0.75, stimSide: "left" }]);
});

test("interrupted without a response: the lick is plotted, and there is no reaction time", () => {
  const records = [record({ trialNum: 0, intervals_0: 30, intervals_1: 31, interrupted: true }, { nose_poke_on: [0.5] })];

  assert.deepEqual(rasterRows(rasterTrials(records), "nose_poke_on"), [{ trial: 1, times: [0.5] }]);
  assert.deepEqual(reactionTimes(trainingTrials(records)), []);
});
