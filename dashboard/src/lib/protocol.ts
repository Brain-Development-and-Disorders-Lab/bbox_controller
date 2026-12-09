// Protocol file format. Keys are snake_case to match the device protocol.
import * as z from "zod";

// Custom types
import { IntervalTrial, ParameterInfo, Protocol, ProtocolParameters, ProtocolParseResult, TimelineItem, TrainingStage, TrainingTrial, TrialParameters } from "../../types";

// Utility libraries
import _ from "lodash";

// Written to `metadata.dashboard_version` in saved files
import { version as DASHBOARD_VERSION } from "../../package.json";

export const PROTOCOL_FORMAT = "bbox-protocol";
export const PROTOCOL_FORMAT_VERSION = 1;

// In display order
export const TRIAL_PARAMETERS: Record<keyof TrialParameters, ParameterInfo> = {
  reaction_window_ms: { label: "Reaction Window", unit: "ms", unlimited: true },
  reward_retrieval_ms: { label: "Reward Retrieval", unit: "ms", unlimited: true },
  inter_trial_interval_ms: { label: "Inter-Trial Interval", unit: "ms" },
  water_reward_ms: { label: "Water Reward", unit: "ms" },
};

export const PROTOCOL_PARAMETERS: Record<keyof ProtocolParameters, ParameterInfo> = {
  session_duration_min: { label: "Session Duration", unit: "min" },
  ...TRIAL_PARAMETERS,
};

// Training stages, numbered as in the training protocol. `parameters` lists the parameters each stage uses, in display order.
export const TRAINING_STAGES: TrainingStage[] = [
  {
    stage: 1,
    name: "Head-Fix Habituation",
    description: "Same hemisphere cue on a random side, with the port light on and water delivered at onset. Ends on a lick.",
    parameters: ["reaction_window_ms", "inter_trial_interval_ms", "water_reward_ms"],
  },
  {
    stage: 2,
    name: "Lever Push",
    description: "Same hemisphere cue on a random side. Either lever push turns the port light on and delivers water.",
    parameters: ["reaction_window_ms", "reward_retrieval_ms", "inter_trial_interval_ms", "water_reward_ms"],
  },
  {
    stage: 3,
    name: "Timed Correct Lever",
    description: "Same hemisphere cue on a random side. A correct lever push within the reaction window turns the port light on and delivers water.",
    parameters: ["reaction_window_ms", "reward_retrieval_ms", "inter_trial_interval_ms", "water_reward_ms"],
  },
  {
    stage: 4,
    name: "Full Task",
    description: "Same or opposite hemisphere cue on a random side. A correct lever push within the reaction window turns the port light on and delivers water.",
    parameters: ["reaction_window_ms", "reward_retrieval_ms", "inter_trial_interval_ms", "water_reward_ms"],
  },
];

// Parameters of a new protocol. The water reward duration is a placeholder value.
export const DEFAULT_PARAMETERS: ProtocolParameters = {
  session_duration_min: 60,
  reaction_window_ms: 0,
  reward_retrieval_ms: 0,
  inter_trial_interval_ms: 20000,
  water_reward_ms: 100,
};

export const trainingStage = (stage: number): TrainingStage | undefined => TRAINING_STAGES.find((entry) => entry.stage === stage);

export const stageParameterKeys = (stage: number): (keyof TrialParameters)[] => trainingStage(stage)?.parameters ?? [];

export const INTERVAL_DESCRIPTION = "Inter-trial interval";

// Schemas. Each `satisfies` clause checks the schema against the matching type in `types/index.d.ts`.

// Durations are whole milliseconds. An empty input is `NaN`.
const wholeNumber = z.int("Must be a whole number");
const duration = wholeNumber.nonnegative();

// Longest valve opening the device accepts, `kMaxPulse` in `device/src/hardware/channels.h`
const MAX_VALVE_OPEN_MS = 10000;

const ParametersSchema = z.strictObject({
  session_duration_min: wholeNumber.positive(),
  reaction_window_ms: duration,
  reward_retrieval_ms: duration,
  inter_trial_interval_ms: duration,
  water_reward_ms: duration.max(MAX_VALVE_OPEN_MS),
}) satisfies z.ZodType<ProtocolParameters>;

const TrialParametersSchema = ParametersSchema.omit({ session_duration_min: true }).partial() satisfies z.ZodType<Partial<TrialParameters>>;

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
    parameters: TrialParametersSchema.optional(),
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
    const ids = new Set<string>();
    protocol.timeline.items.forEach((item, index) => {
      const path = ["timeline", "items", index];
      if (ids.has(item.id)) {
        context.addIssue({ code: "custom", message: `Duplicate Timeline Trial ID "${item.id}"`, path: [...path, "id"] });
      }
      ids.add(item.id);

      // A training item overrides only parameters its stage uses
      if (item.type === "training" && item.parameters) {
        const keys: string[] = stageParameterKeys(item.stage);
        for (const key of Object.keys(item.parameters).filter((key) => !keys.includes(key))) {
          context.addIssue({ code: "custom", message: `Not used by Stage ${formatStage(item.stage)}`, path: [...path, "parameters", key] });
        }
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

// Readable issue location, e.g. `Timeline Trial 3 ("stage_2_1") > parameters > Reaction Window`
const formatIssuePath = (path: PropertyKey[], data: unknown): string => {
  const segment = (key: PropertyKey) => _.get(PROTOCOL_PARAMETERS, [String(key), "label"], String(key));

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

// The duration defaults to the inter-trial interval of the closest training item before `index`, or of the protocol
export const createIntervalTrial = (items: TimelineItem[], index: number, parameters: ProtocolParameters): IntervalTrial => {
  const previous = _.findLast(items.slice(0, index), (item): item is TrainingTrial => item.type === "training");
  return {
    id: uniqueItemId("interval", items),
    type: "interval",
    duration_ms: previous?.parameters?.inter_trial_interval_ms ?? parameters.inter_trial_interval_ms,
    repeat: 1,
    description: INTERVAL_DESCRIPTION,
  };
};

export const createTrainingTrial = (stage: number, items: TimelineItem[]): TrainingTrial => ({
  id: uniqueItemId(`stage_${stage}`, items),
  type: "training",
  stage,
  repeat: 1,
  description: trainingStage(stage)?.description,
});

// e.g. `01`
export const formatStage = (stage: number): string => String(stage).padStart(2, "0");

export const isNoLimit = (info: ParameterInfo, value: number | undefined): boolean => info.unlimited === true && value === 0;

// e.g. `60000 ms`, or `No limit`
export const formatParameter = (info: ParameterInfo, value: number | undefined): string => (isNoLimit(info, value) ? "No limit" : `${value} ${info.unit}`);

export const timelineItemLabel = (item: TimelineItem): string => {
  const label = item.type === "training" ? `Stage ${formatStage(item.stage)}: ${trainingStage(item.stage)?.name}` : `Interval (${item.duration_ms} ms)`;
  return item.repeat > 1 ? `${label} × ${item.repeat}` : label;
};

// Description, then any parameter overrides
export const timelineItemDetails = (item: TimelineItem): string[] => {
  if (item.type === "interval") return [item.description || INTERVAL_DESCRIPTION];
  return [
    item.description || `Training stage ${formatStage(item.stage)}`,
    ...Object.entries(item.parameters ?? {}).map(([key, value]) => {
      const info = TRIAL_PARAMETERS[key as keyof TrialParameters];
      return `${info.label}: ${formatParameter(info, value)}`;
    }),
  ];
};
