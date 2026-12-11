import { IconName } from "@blueprintjs/core";
import { ReactNode } from "react";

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

// One display's position relative to the subject's eye and the grating's size
export type EyeDisplay = { eye_distance_cm: number; radius_deg: number };

// Grating display settings, fixed for a session. Keys are snake_case to match the device. See `src/lib/display.ts`.
export type DisplaySettings = {
  left: EyeDisplay;
  right: EyeDisplay;
  brightness_percent: number;
  border_width_deg: number;
  border_color: "black" | "white";
};

// Sent by the device to every connected dashboard when its connection count changes
export type DeviceInfo = {
  version: string;
  simulated: boolean;
  hostname: string;
  os: string;
  started_at: number;
  // Free space at connection time, -1 if unknown
  storage_free_bytes: number;
};

// The fields edited in the device dialog
export type DeviceEdit = Pick<Device, "id" | "name" | "network">;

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

// Channels the device does not report are absent
export type DeviceInputState = {
  id: Device["id"];
  state: Partial<Record<InputChannel, boolean>>;
};

// A training trial runs the protocol's stage, an interval trial the inter-trial interval
export type TrialType = "training" | "interval";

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
  trial: { trial_type: TrialType; elapsed_ms: number } | null;
  // Completed training trials. The device also sends totals for its task settings file, which the dashboard does not use.
  statistics: { n_trials: number };
};

// The trials table columns used by the statistics plots. Times are seconds from session start, `null` if not recorded.
export type TrialRow = {
  trialNum: number;
  trialType: TrialType;
  intervals_0: number;
  intervals_1: number;
  response_times: number | null;
  // 1 for reward, -1 for error, `null` when no feedback was given
  feedbackType: number | null;
  // -1 for left, 1 for right, 0 for no-go, `null` when the trial has no choice
  choice: number | null;
  stimSide: "left" | "right" | null;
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

// Hardware tests, as named in `shared/commands.json`
export type TestCommand = "test_water_delivery" | "test_input_levers" | "test_input_ir" | "test_led_port" | "test_displays" | "test_led_levers";

// Commands sent to the device, documented in `shared/README.md`. The device validates each command.
export type DeviceCommand =
  // Only `test_displays` has display settings
  | { command: TestCommand; parameter: number; display_settings?: DisplaySettings }
  // The device rejects a dashboard version that differs from its own, and records the version and commit
  | { command: "session_start"; subject: string; protocol: Protocol; display_settings: DisplaySettings; dashboard_version: string; dashboard_commit: string }
  | { command: "session_stop" };

// `failed` names files that could not be written
export type DataSyncResult =
  | { status: "synced"; directory: string; written: number; failed: string[] }
  | { status: "error"; message: string };

// A received data file: `written`, `skipped` if the file already exists in the data directory, or `failed`
export type DataFileStatus = "written" | "skipped" | "failed";

// Sent while a data sync runs: `started` once the device lists the files it will send, then `file` for each file
export type DataSyncProgress =
  | { id: Device["id"]; type: "started"; directory: string; files: string[]; skippedSession: string }
  | { id: Device["id"]; type: "file"; name: string; status: DataFileStatus };

export type DataDirectoryOpenResult =
  | { status: "opened" }
  | { status: "error"; message: string };

// ----- Protocols -----

// What is shown at stimulus onset.
// `vertical_only`: vertical bars on a random display, the other blank. Correct lever is on the same side.
// `vertical_and_horizontal`: one of four equally likely cases — vertical bars on a random display (correct lever same
// side), or horizontal bars on a random display (correct lever opposite side). Only `correct_lever` is valid.
export type StageStimulus = "none" | "vertical_only" | "vertical_and_horizontal";

// Outputs switched on for the length of a phase
export type PhaseOutputs = {
  lever_lights: boolean;
  port_light: boolean;
};

// Bias correction, for `any_lever` only. When one lever is pressed at least `max_presses` times from the start of a
// training trial to the end of its interval, and the other lever is not, the next training trial rewards only the
// opposite lever. Only that one trial is corrected.
export type StageBiasCorrection = {
  enabled: boolean;
  max_presses: number;
};

// The response that earns the reward. With `none`, the reward is delivered at onset, there is no response phase, and the
// window and lights are unused. A `response_window_ms` of 0 is unlimited.
export type StageResponse = PhaseOutputs & {
  accept: "none" | "any_lever" | "correct_lever";
  response_window_ms: number;
  bias_correction: StageBiasCorrection;
};

// A `retrieval_ms` of 0 is unlimited. With `keep_stimulus`, the stimulus stays on until reward retrieval ends.
export type StageReward = PhaseOutputs & {
  valve_time_ms: number;
  retrieval_ms: number;
  keep_stimulus: boolean;
};

// A timeout after an error, with all outputs off and the displays blank
export type StageErrorTimeout = {
  enabled: boolean;
  duration_ms: number;
};

// The trial run on repeat, each followed by the inter-trial interval
export type Stage = {
  stimulus: StageStimulus;
  response: StageResponse;
  reward: StageReward;
  error_timeout: StageErrorTimeout;
  inter_trial_interval_ms: number;
};

// A starting point for a new stage
export type StagePreset = {
  name: string;
  stage: Stage;
};

export type Protocol = {
  format: "bbox-protocol";
  format_version: 2;
  metadata: {
    name: string;
    description: string;
    author: string;
    created_at: string;
    modified_at: string;
    dashboard_version?: string;
  };
  session_duration_min: number;
  stage: Stage;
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

// Starts a data sync when mounted. Can be closed once the sync has finished.
export type DataSyncDialogProps = {
  device: Device;
  onClose: () => void;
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

// A bold label followed by its value. With `spread`, the value is aligned to the right.
export type LabeledRowProps = {
  label: string;
  spread?: boolean;
  fontSize?: string;
  children: ReactNode;
};

// An info icon with a help message shown on hover, hidden while the message is empty
export type InfoTipProps = {
  message: string;
};

// Cancel and confirm buttons for a dialog footer. While `isBusy`, cancel is disabled and confirm shows a spinner.
export type DialogActionsProps = {
  confirmText: string;
  confirmIcon: IconName;
  isBusy?: boolean;
  isConfirmDisabled?: boolean;
  onCancel: () => void;
  onConfirm: () => void;
};

export type EmptyStateProps = {
  icon: IconName;
  message: string;
};

// The newest release when it is newer than this dashboard, otherwise `undefined`
export type UpdateStatusProps = {
  updateVersion?: string;
};

export type StatusIndicatorProps = {
  status?: "good" | "neutral" | "bad";
};

export type ErrorCalloutProps = {
  title: string;
  errors: string[];
};

// Every stimulus presentation the stage can show, with the displays and the response that is correct
export type StimulusPreviewProps = {
  stimulus: StageStimulus;
  accept: StageResponse["accept"];
};

// A read-only list of the stage's settings
export type StageSummaryProps = {
  stage: Stage;
  sessionDurationMin: number;
};

// A whole-millisecond or minute input. Empty is `NaN`, which validation reports. With `unlimited`, an *Unlimited* checkbox
// sets the value to 0.
export type DurationInputProps = {
  value: number;
  unit: "ms" | "min";
  unlimited?: boolean;
  onChange: (value: number) => void;
};

// Adds a new device unless `device` is given. `device` is a snapshot taken when the dialog opens.
export type DeviceEditDialogProps = {
  isOpen: boolean;
  device?: Device;
  // Existing devices, used to block duplicate addresses
  devices: Device[];
  onClose: () => void;
  onSave: (device: DeviceEdit) => void;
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

// ----- Updates -----

// The latest release on GitHub. The renderer compares it with the dashboard's version.
export type UpdateCheckResult =
  | { status: "checked"; latestVersion: string }
  | { status: "error"; message: string };

// ----- Preload -----

// Exposed to the renderer by `preload.js`
export type DashboardAPI = {
  deviceConnect: (device: Device) => void;
  deviceDisconnect: (device: Device) => void;
  deviceCommand: (device: Device, command: DeviceCommand) => void;
  // Copies the device's data files that aren't already in the data directory setting
  deviceDataSync: (device: Device) => Promise<DataSyncResult>;
  // Opens the data directory setting in the file manager
  dataDirectoryOpen: () => Promise<DataDirectoryOpenResult>;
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
  // Requests the latest release from GitHub
  updateCheck: () => Promise<UpdateCheckResult>;
  // Opens the latest release's page in the default browser
  releasePageOpen: () => void;
  // Subscriptions return an unsubscribe function
  onDeviceUpdate: (callback: (update: DeviceUpdate) => void) => () => void;
  onDeviceInfo: (callback: (update: { id: Device["id"]; info: DeviceInfo }) => void) => () => void;
  onDeviceLog: (callback: (log: DeviceLog) => void) => () => void;
  onDeviceTestState: (callback: (update: DeviceTestState) => void) => () => void;
  onDeviceInputState: (callback: (update: DeviceInputState) => void) => () => void;
  onDeviceSessionState: (callback: (update: DeviceSessionState) => void) => () => void;
  onDeviceTrialRecord: (callback: (update: DeviceTrialRecord) => void) => () => void;
  onDeviceDataSyncProgress: (callback: (progress: DataSyncProgress) => void) => () => void;
};

declare global {
  interface Window {
    dashboardAPI: DashboardAPI;
  }

  // Set by Vite, see `vite.config.js`
  const __DASHBOARD_COMMIT__: string;
}
