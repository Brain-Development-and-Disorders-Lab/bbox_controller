// Protocol file format. Keys are snake_case to match the device protocol.
import * as z from "zod";

// Custom types
import { Protocol, ProtocolParseResult, Stage, StagePreset, StageResponse, StageStimulus } from "../../types";

// Utility libraries
import _ from "lodash";

// Written to `metadata.dashboard_version` in saved files
import { DASHBOARD_VERSION } from "./version";

const PROTOCOL_FORMAT = "bbox-protocol";
const PROTOCOL_FORMAT_VERSION = 2;

const DEFAULT_SESSION_DURATION_MIN = 60;

// Choices offered for each stage setting, in display order, with the label shown on the control

export type Option<Value> = { value: Value; label: string };

export const STIMULUS_OPTIONS: Option<StageStimulus>[] = [
  { value: "none", label: "None" },
  { value: "vertical_only", label: "Vertical Only" },
  { value: "vertical_and_horizontal", label: "Vertical and Horizontal" },
];

export const RESPONSE_OPTIONS: Option<StageResponse["accept"]>[] = [
  { value: "none", label: "None" },
  { value: "any_lever", label: "Any Lever" },
  { value: "correct_lever", label: "Corresponding Lever" },
];

// Labels of the stage settings, shared by the editor, the summary, and validation messages
export const LABELS = {
  session_duration_min: "Session Duration",
  stimulus: "Stimulus Presentation",
  accept: "Correct Response",
  response_window_ms: "Response Duration",
  response_lights: "Enable Lights",
  valve_time_ms: "Reward Valve Time",
  retrieval_ms: "Retrieval Window",
  reward_lights: "Enable Lights",
  keep_stimulus: "Show Stimulus",
  bias_correction: "Enable Bias Correction",
  bias_correction_title: "Bias Correction",
  max_presses: "Lever Press Threshold",
  duration_ms: "Interval Duration",
  lever_lights: "Lever Lights",
  port_light: "Port Light",
};

// Help messages shown on hover next to the editor's settings, keyed as in `LABELS`. An empty message shows no icon.
export const HELP_MESSAGES = {
  stimulus: "Specify the stimulus type. \"Vertical Only\" shows vertical bars on a random display, leaving the other blank. \"Vertical and Horizontal\" interleaves four equally likely cases — vertical bars on a random display (correct lever same side) or horizontal bars on a random display (correct lever opposite side). Only \"Corresponding Lever\" is valid with \"Vertical and Horizontal\".",
  accept: "Specify the condition that is accepted as a correct response. \"Corresponding Lever\" requires the lever indicated by the stimulus: the same side as a vertical grating, or the opposite side for a horizontal grating.",
  response_lights: "Lights that are turned on during the \"Stimulus Onset\" and \"Stimulus Response\" stages of the trial.",
  reward_lights: "Lights that are turned on during the \"Reward\" stage of the trial.",
  bias_correction: "When enabled, if a single lever is pressed at least the specified number of times, the next trial's \"Correct Response\" will be set to the opposite lever, regardless of the \"Stimulus Presentation\" setting. This feature is only enabled for trials that have set the \"Correct Response\" to be \"Any Lever\".",
  keep_stimulus: "When enabled, the stimulus will continue to be shown during the \"Reward\" stage of the trial.",
};

// The trial's phases in the order they run, numbered and titled as in the editor and the summary
// `description` is shown under the step's heading in the editor. An empty description shows nothing.
export const STEPS = {
  stimulus: { number: "1", title: "Stimulus Onset", description: "Configure the stimuli presented at the start of a trial. A preview alongside the reward condition is shown below." },
  response: { number: "2", title: "Stimulus Response", description: "Configure the expected trial response, durations, bias correction, and lights enabled during the response period. If \"Correct Response\" is set to \"None\", the trial will immediately advance to the \"Reward\" stage." },
  reward: { number: "3a", title: "Reward", description: "Configure the reward behavior within a trial, including the water delivery duration and lights enabled during the reward period." },
  error_timeout: { number: "3b", title: "Error", description: "Optionally configure an error timeout that immediately starts if the reward conditions are not met." },
  inter_trial_interval: { number: "4", title: "Inter-Trial Interval", description: "Configure the duration of the inter-trial interval that runs immediately after the reward period or the error period (if enabled)." },
};

// The lever press threshold of the presets, and of a stage whose threshold was invalid when bias correction was switched off
export const DEFAULT_MAX_PRESSES = 10;

// Whether the corresponding lever can be the correct response: the stimulus marks its side, so one must be shown
export const correctLeverApplies = (stimulus: StageStimulus): boolean => stimulus !== "none";

// Whether only the corresponding lever is valid: vertical_and_horizontal requires it
export const onlyCorrectLeverApplies = (stimulus: StageStimulus): boolean => stimulus === "vertical_and_horizontal";

// Whether bias correction can be enabled: only when either lever is rewarded
export const biasCorrectionApplies = (stage: Stage): boolean => stage.response.accept === "any_lever";

// Whether the stimulus can stay on through reward retrieval: it must be shown, and cleared by a lever press
export const keepStimulusApplies = (stage: Stage): boolean => stage.response.accept !== "none" && stage.stimulus !== "none";

export type DisplayPattern = "vertical" | "horizontal" | "blank";

// One of the equally likely stimulus presentations, with what each display shows. `side` is the correct lever's side —
// the same as the stimulus display for vertical gratings, the opposite for horizontal gratings.
export type StimulusTrial = {
  side: "left" | "right";
  left: DisplayPattern;
  right: DisplayPattern;
};

// Every stimulus presentation a stage can show, matching `StageTrial::showStimulus()` in
// `device/src/session/trials/stage_trial.cpp`. `side` is the correct lever's side.
// Empty without a stimulus.
export const possibleStimulusTrials = (stimulus: StageStimulus): StimulusTrial[] => {
  if (stimulus === "none") return [];
  if (stimulus === "vertical_only") {
    return [
      { side: "left",  left: "vertical", right: "blank"    },
      { side: "right", left: "blank",    right: "vertical" },
    ];
  }
  // vertical_and_horizontal: four equally likely cases. Correct lever is same side for vertical, opposite for horizontal.
  return [
    { side: "left",  left: "vertical",    right: "blank"      },
    { side: "right", left: "blank",       right: "vertical"   },
    { side: "right", left: "horizontal",  right: "blank"      },
    { side: "left",  left: "blank",       right: "horizontal" },
  ];
};

// Settings shared by the presets: 100 ms of water with the port light on, and no error timeout
const PRESET_BASE = {
  reward: { valve_time_ms: 100, keep_stimulus: false, lever_lights: false, port_light: true },
  error_timeout: { enabled: false, duration_ms: 5000 },
};

// The settings that differ between presets
type PresetOptions = {
  stimulus: StageStimulus;
  accept: StageResponse["accept"];
  biasCorrection: boolean;
  timed: boolean;
};

// Timed presets allow 2 s to respond and 2 s to retrieve the reward, followed by a 3 s inter-trial interval. Untimed
// presets have no response or retrieval limit, and a 20 s inter-trial interval. The lever lights are on during the
// response whenever a lever press is required.
const preset = ({ stimulus, accept, biasCorrection, timed }: PresetOptions): Stage => ({
  stimulus,
  response: {
    lever_lights: accept !== "none",
    port_light: false,
    accept,
    response_window_ms: timed ? 2000 : 0,
    bias_correction: { enabled: biasCorrection, max_presses: DEFAULT_MAX_PRESSES },
  },
  reward: { ...PRESET_BASE.reward, retrieval_ms: timed ? 2000 : 0 },
  error_timeout: { ...PRESET_BASE.error_timeout },
  inter_trial_interval_ms: timed ? 3000 : 20000,
});

// The training stages, numbered as in the training protocol, as starting points for a new stage
export const STAGE_PRESETS: StagePreset[] = [
  { name: "Stage 01: No Visual Cue", stage: preset({ stimulus: "none", accept: "none", biasCorrection: false, timed: false }) },
  { name: "Stage 02: No Visual Cue, Any Lever Press", stage: preset({ stimulus: "none", accept: "any_lever", biasCorrection: true, timed: false }) },
  { name: "Stage 03: Visual Cue, Any Lever Press", stage: preset({ stimulus: "vertical_only", accept: "any_lever", biasCorrection: true, timed: true }) },
  { name: "Stage 04: Visual Cue, Correct Lever Press", stage: preset({ stimulus: "vertical_only", accept: "correct_lever", biasCorrection: false, timed: true }) },
  { name: "Stage 05: Vertical and Horizontal Visual Cues, Correct Lever Press", stage: preset({ stimulus: "vertical_and_horizontal", accept: "correct_lever", biasCorrection: false, timed: true }) },
];

// The stage of a new protocol
const DEFAULT_STAGE = STAGE_PRESETS[0].stage;

// Schemas. Each `satisfies` clause checks the schema against the matching type in `types/index.d.ts`.

// Durations are whole milliseconds. An empty input is `NaN`.
const wholeNumber = z.int("Must be a whole number");
const duration = wholeNumber.nonnegative("Must not be negative");

// Longest output pulse the device accepts, for rewards and output tests. `kMaxPulse` in `device/src/hardware/channels.h`.
export const MAX_PULSE_MS = 10000;

const phaseOutputs = { lever_lights: z.boolean(), port_light: z.boolean() };

const StageSchema = z.strictObject({
  stimulus: z.enum(["none", "vertical_only", "vertical_and_horizontal"]),
  response: z.strictObject({
    accept: z.enum(["none", "any_lever", "correct_lever"]),
    response_window_ms: duration,
    ...phaseOutputs,
    bias_correction: z.strictObject({ enabled: z.boolean(), max_presses: wholeNumber.min(1, "Must be at least 1") }),
  }),
  reward: z.strictObject({
    valve_time_ms: wholeNumber.min(1, "Must be at least 1").max(MAX_PULSE_MS, `Must be at most ${MAX_PULSE_MS}`),
    retrieval_ms: duration,
    keep_stimulus: z.boolean(),
    ...phaseOutputs,
  }),
  error_timeout: z.strictObject({ enabled: z.boolean(), duration_ms: duration }),
  inter_trial_interval_ms: duration,
}).superRefine((stage, context) => {
  if (stage.response.accept === "correct_lever" && stage.stimulus === "none") {
    context.addIssue({ code: "custom", message: "Corresponding Lever requires a stimulus", path: ["response", "accept"] });
  }
  if (stage.stimulus === "vertical_and_horizontal" && stage.response.accept !== "correct_lever") {
    context.addIssue({ code: "custom", message: "Vertical and Horizontal requires Corresponding Lever", path: ["response", "accept"] });
  }
  if (stage.response.bias_correction.enabled && stage.response.accept !== "any_lever") {
    context.addIssue({ code: "custom", message: "Bias correction requires Any Lever as the correct response", path: ["response", "bias_correction", "enabled"] });
  }
  if (stage.error_timeout.enabled && stage.error_timeout.duration_ms === 0) {
    context.addIssue({ code: "custom", message: "Must be positive when the error timeout is on", path: ["error_timeout", "duration_ms"] });
  }
}) satisfies z.ZodType<Stage>;

const ProtocolSchema = z.strictObject({
  format: z.literal(PROTOCOL_FORMAT),
  format_version: z.literal(PROTOCOL_FORMAT_VERSION),
  metadata: z.strictObject({
    name: z.string().trim().min(1, "Protocol name is required"),
    description: z.string().default(""),
    author: z.string().default(""),
    created_at: z.iso.datetime({ offset: true }),
    modified_at: z.iso.datetime({ offset: true }),
    dashboard_version: z.string().optional(),
  }),
  session_duration_min: wholeNumber.positive("Must be positive"),
  stage: StageSchema,
}) satisfies z.ZodType<Protocol>;

// Parses and validates the contents of a protocol file
export const parseProtocol = (contents: string): ProtocolParseResult => {
  let data: unknown;
  try {
    data = JSON.parse(contents);
  } catch (error) {
    return { success: false, errors: [`File is not valid JSON: ${(error as Error).message}`] };
  }

  if (_.get(data, "format") !== PROTOCOL_FORMAT) {
    return { success: false, errors: [`Not a protocol file (expected "format": "${PROTOCOL_FORMAT}")`] };
  }

  return validateProtocol(data);
};

// Validates against the schema and applies defaults
export const validateProtocol = (data: unknown): ProtocolParseResult => {
  const result = ProtocolSchema.safeParse(data);
  if (!result.success) {
    return {
      success: false,
      errors: result.error.issues.map((issue) => issue.path.length > 0 ? `${formatIssuePath(issue.path)}: ${issue.message}` : issue.message),
    };
  }
  return { success: true, protocol: result.data };
};

// Names of the fields in issue paths, as labeled in the dialogs
const FIELD_LABELS: Record<string, string> = {
  ...LABELS,
  stage: "Stage",
  response: STEPS.response.title,
  reward: STEPS.reward.title,
  error_timeout: STEPS.error_timeout.title,
  enabled: "On",
  bias_correction: LABELS.bias_correction_title,
  inter_trial_interval_ms: STEPS.inter_trial_interval.title,
};

// Readable issue location, e.g. `Stage > Response > Response Window`
const formatIssuePath = (path: PropertyKey[]): string => path.map((key) => FIELD_LABELS[String(key)] ?? String(key)).join(" > ");

export const createProtocol = (name: string): Protocol => {
  const now = new Date().toISOString();
  return {
    format: PROTOCOL_FORMAT,
    format_version: PROTOCOL_FORMAT_VERSION,
    metadata: { name, description: "", author: "", created_at: now, modified_at: now },
    session_duration_min: DEFAULT_SESSION_DURATION_MIN,
    stage: _.cloneDeep(DEFAULT_STAGE),
  };
};

// The protocol with the current time as its modified time, and this dashboard's version
export const stampProtocol = (protocol: Protocol): Protocol => ({
  ...protocol,
  metadata: { ...protocol.metadata, modified_at: new Date().toISOString(), dashboard_version: DASHBOARD_VERSION },
});

export const serializeProtocol = (protocol: Protocol): string => JSON.stringify(protocol, null, 2) + "\n";

// Replaces characters that are invalid in file names
export const protocolFileName = (name: string): string => `${name.trim().replace(/[\\/:*?"<>|]+/g, "_")}.json`;

// Handles either path separator
export const fileNameFromPath = (filePath: string): string => filePath.split(/[\\/]/).pop() ?? filePath;
