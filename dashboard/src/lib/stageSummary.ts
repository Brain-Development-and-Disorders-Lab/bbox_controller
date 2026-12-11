// A read-only summary of a stage's settings

// Custom types
import { Stage } from "../../types";

// Protocol labels and options
import { biasCorrectionApplies, keepStimulusApplies, LABELS, Option, RESPONSE_OPTIONS, STEPS, STIMULUS_OPTIONS } from "./protocol";

// e.g. `60000 ms`, or `Unlimited` for a limit of 0
const formatDuration = (ms: number, unlimited = false): string => (unlimited && ms === 0 ? "Unlimited" : `${ms} ms`);

// The lights switched on, e.g. `Lever lights, Port light`, or `Off`
const formatOutputs = (outputs: { lever_lights: boolean; port_light: boolean }): string => {
  const names = [outputs.lever_lights && LABELS.lever_lights, outputs.port_light && LABELS.port_light].filter(Boolean);
  return names.length > 0 ? names.join(", ") : "Off";
};

const optionLabel = <Value>(options: Option<Value>[], value: Value): string => options.find((option) => option.value === value)?.label ?? String(value);

// e.g. `3a. Reward`
const stepTitle = (step: { number: string; title: string }): string => `${step.number}. ${step.title}`;

type SummaryRow = [label: string, value: string];

// The stage's settings as labeled rows, grouped by phase, for a read-only view. Settings that don't apply are left out.
export const stageSummary = (stage: Stage, sessionDurationMin: number): { title: string; rows: SummaryRow[] }[] => {
  const { stimulus, response, reward } = stage;

  const responseRows: SummaryRow[] = [[LABELS.accept, optionLabel(RESPONSE_OPTIONS, response.accept)]];
  if (response.accept !== "none") {
    responseRows.push([LABELS.response_window_ms, formatDuration(response.response_window_ms, true)], [LABELS.response_lights, formatOutputs(response)]);
  }
  if (biasCorrectionApplies(stage)) {
    const correction = response.bias_correction;
    responseRows.push([LABELS.bias_correction_title, correction.enabled ? "On" : "Off"]);
    if (correction.enabled) responseRows.push([LABELS.max_presses, `${correction.max_presses} presses`]);
  }

  const rewardRows: SummaryRow[] = [[LABELS.valve_time_ms, formatDuration(reward.valve_time_ms)], [LABELS.retrieval_ms, formatDuration(reward.retrieval_ms, true)]];
  rewardRows.push([LABELS.reward_lights, formatOutputs(reward)]);
  if (keepStimulusApplies(stage)) rewardRows.push([LABELS.keep_stimulus, reward.keep_stimulus ? "Yes" : "No"]);

  const timeout = stage.error_timeout;
  return [
    { title: stepTitle(STEPS.stimulus), rows: [[LABELS.stimulus, optionLabel(STIMULUS_OPTIONS, stimulus)]] },
    { title: stepTitle(STEPS.response), rows: responseRows },
    { title: stepTitle(STEPS.reward), rows: rewardRows },
    { title: stepTitle(STEPS.error_timeout), rows: [[STEPS.error_timeout.title, timeout.enabled ? `On, ${formatDuration(timeout.duration_ms)}` : "Off"]] },
    { title: stepTitle(STEPS.inter_trial_interval), rows: [[LABELS.duration_ms, formatDuration(stage.inter_trial_interval_ms)]] },
    { title: "Session", rows: [[LABELS.session_duration_min, `${sessionDurationMin} min`]] },
  ];
};
