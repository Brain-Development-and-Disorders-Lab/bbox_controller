// Protocol file format. Keys are snake_case to match the device protocol.
import * as z from "zod";

// Custom types
import { IntervalTrial, Protocol, ProtocolParameters, ProtocolParseResult, TimelineItem, TrainingParameters, TrainingTrial } from "../../types";

// Utility libraries
import _ from "lodash";

// Written to `metadata.dashboard_version` in saved files
import { version as DASHBOARD_VERSION } from "../../package.json";

export const PROTOCOL_FORMAT = "bbox-protocol";
export const PROTOCOL_FORMAT_VERSION = 1;

export const DEFAULT_PARAMETERS: ProtocolParameters = {
  iti_minimum_ms: 100,
  iti_maximum_ms: 1000,
  response_limit_ms: 1000,
  cue_minimum_ms: 5000,
  cue_maximum_ms: 10000,
  hold_minimum_ms: 100,
  hold_maximum_ms: 1000,
  valve_open_ms: 100,
  punishment_ms: 1000,
};

// Display labels for the parameters, in display order
export const PARAMETER_LABELS: Record<keyof ProtocolParameters, string> = {
  iti_minimum_ms: "ITI Minimum",
  iti_maximum_ms: "ITI Maximum",
  response_limit_ms: "Response Limit",
  cue_minimum_ms: "Cue Minimum",
  cue_maximum_ms: "Cue Maximum",
  hold_minimum_ms: "Hold Minimum",
  hold_maximum_ms: "Hold Maximum",
  valve_open_ms: "Valve Open",
  punishment_ms: "Punishment Time",
};

// Range of interval durations. Training items cannot override it.
type IntervalParameter = Exclude<keyof ProtocolParameters, keyof TrainingParameters>;
const INTERVAL_RANGE: [IntervalParameter, IntervalParameter] = ["iti_minimum_ms", "iti_maximum_ms"];

// Ranges training items can override
const TRAINING_PARAMETER_RANGES: [keyof TrainingParameters, keyof TrainingParameters][] = [
  ["cue_minimum_ms", "cue_maximum_ms"],
  ["hold_minimum_ms", "hold_maximum_ms"],
];

// Each `[minimum, maximum]` pair must be ordered
const PARAMETER_RANGES: [keyof ProtocolParameters, keyof ProtocolParameters][] = [INTERVAL_RANGE, ...TRAINING_PARAMETER_RANGES];

// Parameters a training item can override, in display order
export const TRAINING_PARAMETER_KEYS = (Object.keys(PARAMETER_LABELS) as (keyof ProtocolParameters)[]).filter(
  (key): key is keyof TrainingParameters => !(INTERVAL_RANGE as string[]).includes(key),
);

// A message for each training item override of a minimum or maximum outside the protocol's range for that pair
export const trialParameterWarnings = (parameters: ProtocolParameters, overrides: Partial<TrainingParameters> = {}): Partial<Record<keyof TrainingParameters, string>> => {
  const warnings: Partial<Record<keyof TrainingParameters, string>> = {};
  for (const [minimum, maximum] of TRAINING_PARAMETER_RANGES) {
    for (const key of [minimum, maximum]) {
      const value = overrides[key];
      if (value !== undefined && (value < parameters[minimum] || value > parameters[maximum])) {
        warnings[key] = `Outside the protocol range of ${parameters[minimum]}–${parameters[maximum]} ms`;
      }
    }
  }
  return warnings;
};

// A message if an interval's duration is outside the protocol's ITI range
export const intervalDurationWarning = (parameters: ProtocolParameters, duration: number): string | undefined => {
  if (duration < parameters.iti_minimum_ms || duration > parameters.iti_maximum_ms) {
    return `Outside the ITI range of ${parameters.iti_minimum_ms}–${parameters.iti_maximum_ms} ms`;
  }
  return undefined;
};

// Warnings for a timeline item, each prefixed with the field it applies to
export const timelineItemWarnings = (parameters: ProtocolParameters, item: TimelineItem): string[] => {
  if (item.type === "interval") {
    const warning = intervalDurationWarning(parameters, item.duration_ms);
    return warning ? [`Duration: ${warning}`] : [];
  }
  return Object.entries(trialParameterWarnings(parameters, item.parameters)).map(([key, warning]) => `${PARAMETER_LABELS[key as keyof TrainingParameters]}: ${warning}`);
};

// Number of warnings across every timeline item
export const protocolWarningCount = (protocol: Protocol): number =>
  _.sumBy(protocol.timeline.items, (item) => timelineItemWarnings(protocol.parameters, item).length);

// Timeline components available to add
export const INTERVAL_DESCRIPTION = "Inter-trial interval";

// Training stages, numbered from 1
export const TRAINING_STAGES: { stage: number; description: string }[] = [
  { stage: 1, description: "Training stage 01" },
  { stage: 2, description: "Training stage 02" },
  { stage: 3, description: "Training stage 03" },
  { stage: 4, description: "Training stage 04" },
  { stage: 5, description: "Training stage 05" },
  { stage: 6, description: "Training stage 06" },
];

// Schemas. Each `satisfies` clause checks the schema against the matching type in `types/index.d.ts`.

// Durations are whole milliseconds
const duration = z.int().nonnegative();

// Longest valve opening the device accepts, `kMaxPulse` in `device/src/hardware/channels.h`
const MAX_VALVE_OPEN_MS = 10000;

const ParametersSchema = z.strictObject({
  iti_minimum_ms: duration,
  iti_maximum_ms: duration,
  response_limit_ms: duration,
  cue_minimum_ms: duration,
  cue_maximum_ms: duration,
  hold_minimum_ms: duration,
  hold_maximum_ms: duration,
  valve_open_ms: duration.max(MAX_VALVE_OPEN_MS),
  punishment_ms: duration,
}) satisfies z.ZodType<ProtocolParameters>;

const timelineItemBase = {
  id: z.string().min(1),
  description: z.string().optional(),
  repeat: z.int().positive().default(1),
};

// One member per timeline item type
const TimelineItemSchema = z.discriminatedUnion("type", [
  z.strictObject({
    ...timelineItemBase,
    type: z.literal("training"),
    stage: z.int().min(1).max(TRAINING_STAGES.length),
    parameters: ParametersSchema.omit({ iti_minimum_ms: true, iti_maximum_ms: true }).partial().optional(),
  }),
  z.strictObject({
    ...timelineItemBase,
    type: z.literal("interval"),
    duration_ms: duration,
  }),
]) satisfies z.ZodType<TimelineItem>;

const ProtocolSchema = z
  .strictObject({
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
    parameters: ParametersSchema,
    timeline: z.strictObject({
      loop: z.boolean().default(false),
      items: z.array(TimelineItemSchema).min(1, "Timeline must contain at least one item"),
    }),
  })
  .superRefine((protocol, context) => {
    // Check the protocol-wide ranges, and each trial's ranges after applying its overrides
    const checkRanges = (parameters: ProtocolParameters, path: PropertyKey[], overrides?: Partial<TrainingParameters>) => {
      for (const [minimum, maximum] of PARAMETER_RANGES) {
        // A trial only reports ranges it overrides, the protocol-wide check covers the rest
        if (overrides && !(minimum in overrides || maximum in overrides)) continue;
        if (parameters[minimum] > parameters[maximum]) {
          context.addIssue({
            code: "custom",
            message: `${PARAMETER_LABELS[minimum]} (${parameters[minimum]}ms) is greater than ${PARAMETER_LABELS[maximum]} (${parameters[maximum]}ms)`,
            path,
          });
        }
      }
    };
    checkRanges(protocol.parameters, ["parameters"]);

    const ids = new Set<string>();
    protocol.timeline.items.forEach((item, index) => {
      if (ids.has(item.id)) {
        context.addIssue({ code: "custom", message: `Duplicate Timeline Trial ID "${item.id}"`, path: ["timeline", "items", index, "id"] });
      }
      ids.add(item.id);

      if (item.type === "training" && item.parameters) {
        checkRanges({ ...protocol.parameters, ...item.parameters }, ["timeline", "items", index, "parameters"], item.parameters);
      }
    });
  }) satisfies z.ZodType<Protocol>;

// Parses and validates the contents of a protocol file
export const parseProtocol = (contents: string): ProtocolParseResult => {
  let data: unknown;
  try {
    data = JSON.parse(contents);
  } catch (error) {
    return { success: false, errors: [`File is not valid JSON: ${(error as Error).message}`] };
  }

  const format = _.get(data, "format");
  const formatVersion = _.get(data, "format_version");

  // Specific messages for a different format or a newer format version
  if (format !== PROTOCOL_FORMAT) {
    return { success: false, errors: [`Not a protocol file (expected "format": "${PROTOCOL_FORMAT}")`] };
  }
  if (typeof formatVersion === "number" && formatVersion > PROTOCOL_FORMAT_VERSION) {
    return { success: false, errors: [`File uses format version ${formatVersion}, but this dashboard only supports up to version ${PROTOCOL_FORMAT_VERSION}. Update the dashboard to load it.`] };
  }

  return validateProtocol(data);
};

// Validates against the schema and applies defaults
export const validateProtocol = (data: unknown): ProtocolParseResult => {
  const result = ProtocolSchema.safeParse(data);
  if (!result.success) {
    return {
      success: false,
      errors: result.error.issues.map((issue) => issue.path.length > 0 ? `${formatIssuePath(issue.path, data)}: ${issue.message}` : issue.message),
    };
  }
  return { success: true, protocol: result.data };
};

// Readable issue location, e.g. `Timeline Trial 3 ("stage_2") > parameters > Cue Minimum`
const formatIssuePath = (path: PropertyKey[], data: unknown): string => {
  const segment = (key: PropertyKey) => _.get(PARAMETER_LABELS, String(key), String(key));

  if (path[0] === "timeline" && path[1] === "items" && typeof path[2] === "number") {
    const id = _.get(data, ["timeline", "items", path[2], "id"]);
    const item = `Timeline Trial ${path[2] + 1}${typeof id === "string" && id !== "" ? ` ("${id}")` : ""}`;
    return [item, ...path.slice(3).map(segment)].join(" > ");
  }
  return path.map(segment).join(" > ");
};

export const createProtocol = (name: string): Protocol => {
  const now = new Date().toISOString();
  return {
    format: PROTOCOL_FORMAT,
    format_version: PROTOCOL_FORMAT_VERSION,
    metadata: { name, description: "", author: "", created_at: now, modified_at: now },
    parameters: { ...DEFAULT_PARAMETERS },
    timeline: { loop: false, items: [] },
  };
};

// Also records the modified time and dashboard version
export const serializeProtocol = (protocol: Protocol): string => {
  const metadata = { ...protocol.metadata, modified_at: new Date().toISOString(), dashboard_version: DASHBOARD_VERSION };
  return JSON.stringify({ ...protocol, metadata }, null, 2) + "\n";
};

// Replaces characters that are invalid in file names
export const protocolFileName = (name: string): string => `${name.trim().replace(/[\\/:*?"<>|]+/g, "_")}.json`;

// Handles either path separator
export const fileNameFromPath = (filePath: string): string => filePath.split(/[\\/]/).pop() ?? filePath;

// First unused ID of the form `{prefix}_{n}`
const uniqueItemId = (prefix: string, items: TimelineItem[]): string => {
  const ids = new Set(items.map((item) => item.id));
  let n = 1;
  while (ids.has(`${prefix}_${n}`)) n++;
  return `${prefix}_${n}`;
};

// The duration defaults to the protocol's ITI minimum, or the default ITI minimum if that is empty
export const createIntervalTrial = (items: TimelineItem[], parameters: ProtocolParameters): IntervalTrial => ({
  id: uniqueItemId("interval", items),
  type: "interval",
  duration_ms: Number.isNaN(parameters.iti_minimum_ms) ? DEFAULT_PARAMETERS.iti_minimum_ms : parameters.iti_minimum_ms,
  repeat: 1,
  description: INTERVAL_DESCRIPTION,
});

export const createTrainingTrial = (stage: number, items: TimelineItem[]): TrainingTrial => ({
  id: uniqueItemId(`stage_${stage}`, items),
  type: "training",
  stage,
  repeat: 1,
  description: TRAINING_STAGES.find((entry) => entry.stage === stage)?.description,
});

// e.g. `01`
export const formatStage = (stage: number): string => String(stage).padStart(2, "0");

export const timelineItemLabel = (item: TimelineItem): string => {
  const label = item.type === "training" ? `Training: Stage ${formatStage(item.stage)}` : `Interval (${item.duration_ms}ms)`;
  return item.repeat > 1 ? `${label} × ${item.repeat}` : label;
};

// Description, then any parameter overrides
export const timelineItemDetails = (item: TimelineItem): string[] => {
  const lines = [item.description || (item.type === "interval" ? INTERVAL_DESCRIPTION : `Training stage ${formatStage(item.stage)}`)];
  if (item.type === "training" && item.parameters) {
    for (const [key, value] of Object.entries(item.parameters)) {
      lines.push(`${PARAMETER_LABELS[key as keyof ProtocolParameters]}: ${value}ms`);
    }
  }
  return lines;
};
