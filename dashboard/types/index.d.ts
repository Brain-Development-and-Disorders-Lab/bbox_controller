import { IconName } from "@blueprintjs/core";

// ----- Devices -----

export type Device = {
  id: string;
  name: string;
  status: "disconnected" | "disconnecting" | "connected" | "connecting";
  network: {
    host: string;
    port: number;
  };
  // Reported by the device when connected
  info?: DeviceInfo;
  displaySettings: DisplaySettings;
};

// Grating display settings, fixed for a session. Keys are snake_case to match the device. See `src/lib/display.ts`.
export type DisplaySettings = {
  left: { eye_distance_cm: number; radius_deg: number };
  right: { eye_distance_cm: number; radius_deg: number };
  brightness_percent: number;
  border_width_deg: number;
  border_color: "black" | "white";
};

// Sent by the device when the dashboard connects
export type DeviceInfo = {
  version: string;
  simulated: boolean;
  hostname: string;
  os: string;
  started_at: number;
  // Free space at connection time, -1 if unknown
  storage_free_bytes: number;
};

// Persisted subset of `Device`. `fromStoredDevice()` in `App.tsx` uses the default display settings when they are absent.
export type StoredDevice = Pick<Device, "id" | "name" | "network"> & Partial<Pick<Device, "displaySettings">>;

export type DevicesLoadResult =
  | { status: "loaded"; devices: StoredDevice[] }
  | { status: "error"; message: string; devices: StoredDevice[] };

export type DevicesSaveResult =
  | { status: "saved" }
  | { status: "error"; message: string };

// ----- Device communication -----

export type DeviceUpdate = {
  id: Device["id"];
  status: "connected" | "disconnected";
  error?: string;
};

export type DeviceLog = {
  id: Device["id"];
  level: "trace" | "debug" | "info" | "success" | "warning" | "error" | "critical";
  timestamp: number;
  message: string;
};

export type DeviceTestState = {
  id: Device["id"];
  test: string;
  state: "running" | "passed" | "failed";
};

// Every input and output on the device
export type InputChannel =
  | "left_lever"
  | "left_lever_light"
  | "right_lever"
  | "right_lever_light"
  | "nose_poke"
  | "nose_light"
  | "water_valve";

export type DeviceInputState = {
  id: Device["id"];
  state: Record<InputChannel, boolean>;
};

// Running totals for the active session
export type SessionStatistics = {
  n_trials: number;
  n_correct_trials: number;
  n_nose_pokes: number;
  n_left_lever_presses: number;
  n_right_lever_presses: number;
  n_rewards: number;
};

// Elapsed times are measured at send time on the device. `received_at` is the arrival time in milliseconds since the epoch.
export type DeviceSessionState = {
  id: Device["id"];
  received_at: number;
  state: "idle" | "running" | "completed" | "stopped";
  protocol_name: string;
  subject: string;
  // Relative to the device data root, e.g. `Subjects/M001/2026-10-20/001`. Empty before the first session.
  session_path: string;
  session_elapsed_ms: number;
  trial: { trial_num: number; item_id: TimelineItem["id"]; elapsed_ms: number } | null;
  statistics: SessionStatistics;
};

// The trials table columns used by the statistics plots. Times are seconds from session start, `null` if not recorded.
export type TrialRow = {
  trialNum: number;
  trialType: "training" | "interval";
  intervals_0: number;
  intervals_1: number;
  stimOn_times: number | null;
  response_times: number | null;
  // 1 for reward, -1 for error, `null` when no feedback was given
  feedbackType: number | null;
  // -1 for left, 1 for right, 0 for no-go, `null` when the trial has no choice
  choice: number | null;
  cueSide: "left" | "right" | null;
  // Seconds the water valve was opened for rewards in the trial, 0 if none
  rewardValveTime: number;
  // The session ended before the trial completed
  interrupted: boolean;
};

// A finished trial. `states` are [start, end] pairs, one per entry into the state, keyed by state name such as
// `reward_retrieval`. `events` are times keyed by event name such as `nose_poke_on`. Both are seconds from the trial's start.
export type TrialRecord = {
  trial: TrialRow;
  states: Record<string, [number, number][]>;
  events: Record<string, number[]>;
};

export type DeviceTrialRecord = TrialRecord & { id: Device["id"] };

export type PlotSaveResult =
  | { status: "saved"; filePath: string }
  | { status: "canceled" }
  | { status: "error"; message: string };

// Commands sent to the device, documented in `shared/README.md`. Device messages are validated in `main.js`.
export type DeviceCommand =
  // Hardware tests, named in `shared/commands.json`. Only `test_displays` has display settings.
  | { command: string; parameter: number; display_settings?: DisplaySettings }
  | { command: "session_start"; subject: string; protocol: Protocol; display_settings: DisplaySettings }
  | { command: "session_stop" };

// `failed` names files that could not be written
export type DataSyncResult =
  | { status: "synced"; directory: string; written: number; failed: string[] }
  | { status: "error"; message: string };

// ----- Protocols -----

// Timeline item parameters. A `reaction_window_ms` or `reward_retrieval_ms` of 0 is no limit. `inter_trial_interval_ms` applies to interval items, the others to training items.
export type TrialParameters = {
  reaction_window_ms: number;
  reward_retrieval_ms: number;
  inter_trial_interval_ms: number;
  water_reward_ms: number;
};

// Protocol defaults for every parameter, plus the session duration
export type ProtocolParameters = TrialParameters & {
  session_duration_min: number;
};

// Display information for a parameter. 0 is no limit for an `unlimited` parameter.
export type ParameterInfo = {
  label: string;
  unit: "ms" | "min";
  unlimited?: boolean;
};

export type TrainingStage = {
  stage: number;
  name: string;
  description: string;
  parameters: (keyof TrialParameters)[];
};

type TimelineItemBase = {
  id: string;
  description?: string;
  repeat: number;
};

// `parameters` overrides protocol parameters the stage uses
export type TrainingTrial = TimelineItemBase & {
  type: "training";
  stage: number;
  parameters?: Partial<TrialParameters>;
};

// `parameters` overrides the protocol's inter-trial interval
export type IntervalTrial = TimelineItemBase & {
  type: "interval";
  parameters?: Partial<Pick<TrialParameters, "inter_trial_interval_ms">>;
};

export type TimelineItem = TrainingTrial | IntervalTrial;

export type Protocol = {
  format: "bbox-protocol";
  format_version: 1;
  metadata: {
    name: string;
    description: string;
    author: string;
    created_at: string;
    modified_at: string;
    dashboard_version?: string;
  };
  parameters: ProtocolParameters;
  timeline: {
    loop: boolean;
    items: TimelineItem[];
  };
};

export type ProtocolParseResult =
  | { success: true; protocol: Protocol }
  | { success: false; errors: string[] };

// Checked and loaded onto a device
export type LoadedProtocol = {
  filePath: string;
  protocol: Protocol;
};

// Picked for review before loading
export type PendingProtocolFile = {
  filePath: string;
  result: ProtocolParseResult;
};

export type ProtocolOpenResult =
  | { status: "opened"; filePath: string; contents: string }
  | { status: "canceled" }
  | { status: "error"; filePath: string; message: string };

export type ProtocolSaveResult =
  | { status: "saved"; filePath: string }
  | { status: "canceled" }
  | { status: "error"; message: string };

// ----- Settings -----

// Absolute paths, stored in `settings.json` in the application's user data folder
export type Settings = {
  // Synced device data is written here
  dataDirectory: string;
  // Protocol files are opened from and saved to here
  protocolDirectory: string;
  // Holds `devices.json`
  devicesDirectory: string;
};

// `settings` falls back to `defaults` for anything missing or unreadable
export type SettingsLoadResult =
  | { status: "loaded"; settings: Settings; defaults: Settings }
  | { status: "error"; message: string; settings: Settings; defaults: Settings };

export type SettingsSaveResult =
  | { status: "saved" }
  | { status: "error"; message: string };

// ----- Component props -----

export type DeviceTabProps = {
  device: Device;
  // Called with the display settings saved in the dialog
  onDisplaySettingsSave: (settings: DisplaySettings) => void;
};

// Shown while mounted
export type StatisticsDialogProps = {
  // Training and interval trials, in any order
  records: TrialRecord[];
  // The session's folder relative to the data root, e.g. `Subjects/M001/2026-10-20/001`
  sessionPath: string;
  // Shown as Running or Stopped above the plots
  isSessionRunning: boolean;
  onClose: () => void;
};

export type DisplaySettingsDialogProps = {
  isOpen: boolean;
  settings: DisplaySettings;
  // Read-only while a session is running
  isLocked: boolean;
  onClose: () => void;
  // Called with valid settings only
  onSave: (settings: DisplaySettings) => void;
};

export type EmptyStateProps = {
  icon: IconName;
  message: string;
};

export type StatusIndicatorProps = {
  status?: "good" | "neutral" | "bad";
};

export type ErrorCalloutProps = {
  title: string;
  errors: string[];
};

export type ProtocolTimelineProps = {
  items: TimelineItem[];
  selectedIndex?: number;
  onSelect?: (index: number) => void;
};

// Protocol or trial parameters, editable when `onChange` is given. With `defaults`, a parameter left unset uses its default,
// shown as a placeholder, and clearing an input passes `undefined`.
export type ProtocolParameterListProps = {
  parameters: Partial<ProtocolParameters>;
  // Parameters shown, all if not given
  keys?: (keyof ProtocolParameters)[];
  defaults?: ProtocolParameters;
  onChange?: (key: keyof ProtocolParameters, value: number | undefined) => void;
};

// Adds a new device unless `device` is given
export type DeviceEditDialogProps = {
  isOpen: boolean;
  device?: Device;
  // Existing devices, used to block duplicate addresses
  devices: Device[];
  onClose: () => void;
  onSave: (device: Device) => void;
  // Called once removal of the edited device has been confirmed
  onRemove: (device: Device) => void;
};

export type SettingsDialogProps = {
  isOpen: boolean;
  // The devices directory can only change while every device is disconnected
  isDevicesDirectoryLocked: boolean;
  onClose: () => void;
  // Called once the settings have been written
  onSave: (saved: Settings, previous: Settings) => void;
};

// Creates a new protocol unless `loaded` is given
export type ProtocolEditDialogProps = {
  isOpen: boolean;
  loaded?: LoadedProtocol;
  onClose: () => void;
  // Called with the saved file once it has been written
  onSave: (saved: LoadedProtocol) => void;
};

export type ProtocolLoadDialogProps = {
  isOpen: boolean;
  file?: PendingProtocolFile;
  onClose: () => void;
  onConfirm: (loaded: LoadedProtocol) => void;
};

// ----- Preload -----

// Exposed to the renderer by `preload.js`
export type DashboardAPI = {
  deviceConnect: (device: Device) => void;
  deviceDisconnect: (device: Device) => void;
  deviceCommand: (device: Device, command: DeviceCommand) => void;
  // Copies the device's data files that aren't already in the data directory setting
  deviceDataSync: (device: Device) => Promise<DataSyncResult>;
  // Devices persisted between launches
  devicesLoad: () => Promise<DevicesLoadResult>;
  devicesSave: (devices: StoredDevice[]) => Promise<DevicesSaveResult>;
  // Shows an open dialog starting in the protocol directory setting
  protocolOpen: () => Promise<ProtocolOpenResult>;
  // Shows a save dialog starting at `defaultPath`, or in the protocol directory setting if it is only a file name
  protocolSave: (defaultPath: string, contents: string) => Promise<ProtocolSaveResult>;
  settingsLoad: () => Promise<SettingsLoadResult>;
  // Copies `devices.json` when the devices directory changes, unless the new directory already has one
  settingsSave: (settings: Settings) => Promise<SettingsSaveResult>;
  // Shows a folder picker, resolving to `undefined` if it is canceled
  directoryChoose: (title: string, defaultPath: string) => Promise<string | undefined>;
  // Shows a save dialog starting in the session's folder under the data directory setting, and writes the PNG data URL
  plotSave: (sessionPath: string, fileName: string, dataUrl: string) => Promise<PlotSaveResult>;
  // Subscriptions return an unsubscribe function
  onDeviceUpdate: (callback: (update: DeviceUpdate) => void) => () => void;
  onDeviceInfo: (callback: (update: { id: Device["id"]; info: DeviceInfo }) => void) => () => void;
  onDeviceLog: (callback: (log: DeviceLog) => void) => () => void;
  onDeviceTestState: (callback: (update: DeviceTestState) => void) => () => void;
  onDeviceInputState: (callback: (update: DeviceInputState) => void) => () => void;
  onDeviceSessionState: (callback: (update: DeviceSessionState) => void) => () => void;
  onDeviceTrialRecord: (callback: (update: DeviceTrialRecord) => void) => () => void;
};

declare global {
  interface Window {
    dashboardAPI: DashboardAPI;
  }
}
