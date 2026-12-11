// Protocol file format. Keys are snake_case to match the device protocol.
import * as z from "zod";

// Custom types
import { Protocol, ProtocolParseResult, Stage, StagePreset, StageResponse, StageStimulus } from "../../types";

// Utility libraries
import _ from "lodash";

// Written to `metadata.dashboard_version` in saved files
import { version as DASHBOARD_VERSION } from "../../package.json";

const PROTOCOL_FORMAT = "bbox-protocol";
const PROTOCOL_FORMAT_VERSION = 2;

const DEFAULT_SESSION_DURATION_MIN = 60;

// Choices offered for each stage setting, in display order, with the label shown on the control

export type Option<Value> = { value: Value; label: string };

export const STIMULUS_OPTIONS: Option<StageStimulus>[] = [
  { value: "none", label: "None" },
  { value: "single_hemisphere", label: "Single hemisphere" },
  { value: "both_hemispheres", label: "Both hemispheres" },
];

export const RESPONSE_OPTIONS: Option<StageResponse["accept"]>[] = [
  { value: "none", label: "None" },
  { value: "any_lever", label: "Either lever" },
  { value: "correct_lever", label: "Correct lever" },
];

// Labels of the stage settings, shared by the editor, the summary, and validation messages
export const LABELS = {
  session_duration_min: "Session Duration",
  stimulus: "Stimulus",
  accept: "Correct Response",
  response_window_ms: "Response Window",
  response_lights: "Lights during response",
  valve_time_ms: "Reward Valve Time",
  retrieval_ms: "Retrieval Window",
  reward_lights: "Lights during reward",
  keep_stimulus: "Keep stimulus on",
  duration_ms: "Duration",
  lever_lights: "Lever lights",
  port_light: "Port light",
};

// The trial's phases in the order they run, numbered and titled as in the editor and the summary
export const STEPS = {
  stimulus: { number: "1", title: "Stimulus Onset" },
  response: { number: "2", title: "Response" },
  reward: { number: "3a", title: "Reward" },
  error_timeout: { number: "3b", title: "Error Timeout" },
  inter_trial_interval: { number: "4", title: "Inter-Trial Interval" },
};

// Whether the stimulus can stay on through reward retrieval: it must be shown, and cleared by a lever press
export const keepStimulusApplies = (stage: Stage): boolean => stage.response.accept !== "none" && stage.stimulus !== "none";

export type DisplayPattern = "vertical" | "horizontal" | "blank";

// One of the equally likely stimulus presentations, with what each display shows. The correct lever is on the stimulus side.
export type StimulusTrial = {
  side: "left" | "right";
  left: DisplayPattern;
  right: DisplayPattern;
};

// Every stimulus presentation a stage can show, matching `StageTrial::showStimulus()` in
// `device/src/session/trials/stage_trial.cpp`.
// Empty without a stimulus.
export const possibleStimulusTrials = (stimulus: StageStimulus): StimulusTrial[] => {
  if (stimulus === "none") return [];
  const other: DisplayPattern = stimulus === "both_hemispheres" ? "horizontal" : "blank";
  return [
    { side: "left", left: "vertical", right: other },
    { side: "right", left: other, right: "vertical" },
  ];
};

// Settings shared by the presets: no response window limit or lights, 100 ms of water with the port light on, no error
// timeout, and a 20 s inter-trial interval
const PRESET_BASE = {
  response: { response_window_ms: 0, lever_lights: false, port_light: false },
  reward: { valve_time_ms: 100, retrieval_ms: 0, keep_stimulus: false, lever_lights: false, port_light: true },
  error_timeout: { enabled: false, duration_ms: 5000 },
  inter_trial_interval_ms: 20000,
};

// A preset whose response is accepted within `windowMs`, and whose reward is retrieved within `retrievalMs`
const preset = (stimulus: StageStimulus, accept: StageResponse["accept"], windowMs = 0, retrievalMs = 0): Stage => ({
  ...PRESET_BASE,
  stimulus,
  response: { ...PRESET_BASE.response, accept, response_window_ms: windowMs },
  reward: { ...PRESET_BASE.reward, retrieval_ms: retrievalMs },
});

// The training stages, numbered as in the training protocol, as starting points for a new stage
export const STAGE_PRESETS: StagePreset[] = [
  { name: "Stage 01: Head-Fix Habituation", stage: preset("single_hemisphere", "none") },
  { name: "Stage 02: Lever Push", stage: preset("single_hemisphere", "any_lever") },
  { name: "Stage 03: Timed Correct Lever", stage: preset("single_hemisphere", "correct_lever", 60000, 2000) },
  { name: "Stage 04: Full Task", stage: preset("both_hemispheres", "correct_lever", 60000, 2000) },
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
  stimulus: z.enum(["none", "single_hemisphere", "both_hemispheres"]),
  response: z.strictObject({ accept: z.enum(["none", "any_lever", "correct_lever"]), response_window_ms: duration, ...phaseOutputs }),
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
    context.addIssue({ code: "custom", message: "The correct lever requires a stimulus", path: ["response", "accept"] });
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
