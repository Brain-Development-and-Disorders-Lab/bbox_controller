import { app, BrowserWindow, dialog, ipcMain, net, shell } from "electron";
import { constants } from "fs";
import { access, copyFile, mkdir, readdir, readFile, rename, writeFile } from "fs/promises";
import path from "path";
import consola from "consola";
import semver from "semver";
import { WebSocket } from "ws";
import * as z from "zod";

let mainWindow;

// Open sockets, keyed by `Device.id`
const connectedDevices = new Map();

const notifyDashboard = (channel, payload) => {
  mainWindow?.webContents.send(channel, payload);
};

const sendDeviceUpdate = (id, status, error) => {
  notifyDashboard("device-update", { id, status, error });
};

// Returns whether the command was sent
const sendCommandToDevice = (id, command) => {
  const ws = connectedDevices.get(id);
  if (ws?.readyState !== WebSocket.OPEN) {
    consola.error(`Cannot send: Device ${id} is not connected.`);
    return false;
  }
  ws.send(JSON.stringify(command));
  return true;
};

// ----- Device messages -----

// Not strict: unknown fields are ignored
const count = z.int().nonnegative();
const DeviceMessageSchema = z.discriminatedUnion("type", [
  // Sent to every connected dashboard when the device's connection count changes
  z.object({
    type: z.literal("device_info"),
    version: z.string(),
    simulated: z.boolean(),
    hostname: z.string(),
    os: z.string(),
    started_at: z.number(),
    // -1 if the device could not read it
    storage_free_bytes: z.number(),
  }),
  z.object({
    type: z.literal("log"),
    level: z.enum(["trace", "debug", "info", "success", "warning", "error", "critical"]),
    timestamp: z.number(),
    message: z.string(),
  }),
  z.object({
    type: z.literal("test_state"),
    test: z.string(),
    state: z.enum(["running", "passed", "failed"]),
  }),
  // Channels the device does not report are absent
  z.object({
    type: z.literal("input_state"),
    state: z.partialRecord(
      z.enum(["left_lever", "left_lever_light", "right_lever", "right_lever_light", "nose_poke", "nose_light", "water_valve"]),
      z.boolean()
    ),
  }),
  // Elapsed times are measured at send time on the device
  z.object({
    type: z.literal("session_state"),
    state: z.enum(["idle", "running", "completed", "stopped"]),
    protocol_name: z.string().default(""),
    subject: z.string().default(""),
    // Relative to the device data root: `Subjects/<subject>/<date>/<number>`, empty before the first session. Used as a
    // folder under the data directory setting. Other paths are rejected.
    session_path: z.string().regex(/^(Subjects\/(?!\.\.?\/)[^/\\]+\/\d{4}-\d{2}-\d{2}\/\d{3,})?$/).default(""),
    session_elapsed_ms: count,
    trial: z.object({ trial_type: z.enum(["training", "interval"]), elapsed_ms: count }).nullable(),
    statistics: z.object({ n_trials: count }),
  }),
  // Trials table columns used by the statistics plots, with the trial's states and events
  z.object({
    type: z.literal("trial_record"),
    trial: z.object({
      trialNum: count,
      trialType: z.enum(["training", "interval"]),
      intervals_0: z.number(),
      intervals_1: z.number(),
      response_times: z.number().nullable(),
      feedbackType: z.number().nullable(),
      choice: z.number().nullable(),
      stimSide: z.enum(["left", "right"]).nullable(),
      rewardValveTime: z.number(),
      interrupted: z.boolean(),
    }),
    // [start, end] pairs in seconds from the trial's start, one per entry into the state, keyed by state name
    states: z.record(z.string(), z.array(z.tuple([z.number(), z.number()]))),
    // Seconds from the trial's start, keyed by event name
    events: z.record(z.string(), z.array(z.number())),
  }),
  // The files the device will send for a `data_sync`, and the session it skipped because it is being recorded
  z.object({
    type: z.literal("data_sync_started"),
    files: z.array(z.string()),
    skipped_session: z.string(),
  }),
  z.object({
    type: z.literal("data_file"),
    name: z.string().min(1),
    contents: z.string(),
  }),
  z.object({
    type: z.literal("data_sync_complete"),
    error: z.string().optional(),
  }),
]);

// Sent by the device but not used by the dashboard
const IGNORED_MESSAGE_TYPES = new Set(["input_event"]);

const deviceMessageHandlers = {
  device_info: (id, { type, ...info }) => notifyDashboard("device-info", { id, info }),
  log: (id, { level, timestamp, message }) => notifyDashboard("device-log", { id, level, timestamp, message }),
  test_state: (id, { test, state }) => notifyDashboard("device-test-state", { id, test, state }),
  input_state: (id, { state }) => notifyDashboard("device-input-state", { id, state }),
  // Adds `received_at`, the arrival time in milliseconds since the epoch
  session_state: (id, { type, ...state }) => notifyDashboard("device-session-state", { id, received_at: Date.now(), ...state }),
  trial_record: (id, { type, ...record }) => notifyDashboard("device-trial-record", { id, ...record }),
  data_sync_started: (id, started) => startDataSync(id, started),
  data_file: (id, file) => receiveDataFile(id, file),
  data_sync_complete: (id, { error }) => completeDataSync(id, error),
};

// ----- Device connections -----

// Limit for opening a connection, and for closing one before the socket is destroyed
const CONNECTION_TIMEOUT_MS = 5000;
// A connection with no pong between two pings is closed
const HEARTBEAT_INTERVAL_MS = 5000;

ipcMain.on("device-connect", (event, device) => {
  const url = `ws://${device.network.host}:${device.network.port}`;
  consola.start(`Connecting to: ${url}`);

  // Closes any existing connection for this device
  const existing = connectedDevices.get(device.id);
  if (existing) {
    existing.removeAllListeners();
    existing.on("error", () => {});
    existing.terminate();
    connectedDevices.delete(device.id);
    finishDataSync(device.id, { status: "error", message: "Device reconnected during sync" });
  }

  let ws;
  try {
    ws = new WebSocket(url, { handshakeTimeout: CONNECTION_TIMEOUT_MS });
  } catch (error) {
    sendDeviceUpdate(device.id, "disconnected", error.message);
    return;
  }
  connectedDevices.set(device.id, ws);

  // Set when the heartbeat closes the connection
  let closeError;

  ws.on("open", () => {
    consola.success(`Successfully connected to device: ${url}`);
    sendDeviceUpdate(device.id, "connected");

    let isResponding = true;
    ws.on("pong", () => {
      isResponding = true;
    });
    const heartbeat = setInterval(() => {
      if (ws.readyState !== WebSocket.OPEN) {
        clearInterval(heartbeat);
      } else if (!isResponding) {
        consola.warn(`No response from ${url}, closing the connection`);
        closeError = "Device stopped responding";
        ws.terminate();
      } else {
        isResponding = false;
        ws.ping();
      }
    }, HEARTBEAT_INTERVAL_MS);
  });

  ws.on("message", (data) => {
    let message;
    try {
      message = JSON.parse(data.toString());
    } catch {
      consola.warn(`Unparseable message from ${url}:`, data.toString());
      return;
    }

    if (IGNORED_MESSAGE_TYPES.has(message?.type)) return;
    if (!Object.hasOwn(deviceMessageHandlers, message?.type)) {
      consola.info(`Unhandled message from ${url}:`, message);
      return;
    }
    const parsed = DeviceMessageSchema.safeParse(message);
    if (!parsed.success) {
      consola.warn(`Invalid "${message.type}" message from ${url}:`, z.prettifyError(parsed.error));
      return;
    }
    deviceMessageHandlers[parsed.data.type](device.id, parsed.data);
  });

  ws.on("error", (err) => {
    const message = err.message !== "" ? err.message : "No additional information.";
    consola.error(`Socket error on ${url}:`, message);
    sendDeviceUpdate(device.id, "disconnected", message);
  });

  ws.on("close", () => {
    consola.info(`Disconnected from ${url}`);
    if (connectedDevices.get(device.id) === ws) {
      connectedDevices.delete(device.id);
      finishDataSync(device.id, { status: "error", message: "Device disconnected during sync" });
    }
    sendDeviceUpdate(device.id, "disconnected", closeError);
  });
});

ipcMain.on("device-disconnect", (event, device) => {
  const ws = connectedDevices.get(device.id);
  if (!ws) {
    consola.warn(`No active connection to disconnect: ${device.id}`);
    sendDeviceUpdate(device.id, "disconnected");
    return;
  }

  consola.start(`Disconnecting from: ${device.id}`);
  ws.close();
  setTimeout(() => ws.terminate(), CONNECTION_TIMEOUT_MS);
});

ipcMain.on("device-command", (event, device, command) => {
  sendCommandToDevice(device.id, command);
});

// ----- Data sync -----
// Device files are named relative to the device data root, e.g. `Subjects/<subject>/<date>/<number>/...`.
// They are written to the same relative paths under the data directory setting (the "sync folder").
// The dashboard sends the files it already has under `Subjects`. The device lists the missing files in
// `data_sync_started`, sends each one, then `data_sync_complete`, and keeps its own copies. Progress is forwarded to
// the renderer for the sync dialog.

const DATA_SYNC_TIMEOUT_MS = 30000;

// Syncs in progress, keyed by `Device.id`
const dataSyncs = new Map();

ipcMain.handle("device-data-sync", async (event, device) => {
  if (dataSyncs.has(device.id)) {
    return { status: "error", message: "A sync is already in progress for this device" };
  }

  let directory;
  let existing;
  try {
    directory = (await loadSettings()).settings.dataDirectory;
    existing = await listFiles(directory);
  } catch (error) {
    return { status: "error", message: `Could not read the data directory: ${error.message}` };
  }

  if (!sendCommandToDevice(device.id, { command: "data_sync", exclude: existing })) {
    return { status: "error", message: "Device is not connected" };
  }

  consola.start(`Syncing files from ${device.id} to ${directory}`);
  return new Promise((resolve) => {
    const sync = { directory, writes: [], resolve, timer: undefined };
    dataSyncs.set(device.id, sync);
    resetDataSyncTimer(device.id, sync);
  });
});

// Device data folder within the sync folder. Other files in the sync folder are not listed.
const DATA_SUBJECTS_FOLDER = "Subjects";

// Paths of every file under `directory/Subjects`, relative to `directory` and `/`-separated, as the device names them
const listFiles = async (directory) => {
  let entries;
  try {
    entries = await readdir(path.join(directory, DATA_SUBJECTS_FOLDER), { recursive: true, withFileTypes: true });
  } catch (error) {
    // The folder does not exist yet
    if (error.code === "ENOENT") return [];
    throw error;
  }
  return entries
    .filter((entry) => entry.isFile())
    .map((entry) => path.relative(directory, path.join(entry.parentPath, entry.name)).split(path.sep).join("/"));
};

// Sends `device-data-sync-progress` to the renderer: `started` with the files the device will send, then `file` for each
// file once it has been written, failed, or skipped
const sendDataSyncProgress = (id, progress) => notifyDashboard("device-data-sync-progress", { id, ...progress });

const startDataSync = (id, { files, skipped_session }) => {
  const sync = dataSyncs.get(id);
  if (!sync) return;
  resetDataSyncTimer(id, sync);
  sendDataSyncProgress(id, { type: "started", directory: sync.directory, files, skippedSession: skipped_session });
};

// Records a file's result and reports it to the renderer. A write that finishes after its sync has ended is not reported.
const addDataFileResult = (id, sync, name, write) => {
  sync.writes.push(write.then((status) => {
    if (dataSyncs.get(id) === sync) sendDataSyncProgress(id, { type: "file", name, status });
    return { name, status };
  }));
};

// Each file from the device restarts the timeout
const resetDataSyncTimer = (id, sync) => {
  clearTimeout(sync.timer);
  sync.timer = setTimeout(() => finishDataSync(id, { status: "error", message: "Device stopped responding during sync" }, sync), DATA_SYNC_TIMEOUT_MS);
};

// Writes inside the sync folder only, and does not overwrite existing files
const receiveDataFile = (id, { name, contents }) => {
  const sync = dataSyncs.get(id);
  if (!sync) {
    consola.warn(`Ignoring data file "${name}" from ${id}, no sync in progress`);
    return;
  }
  resetDataSyncTimer(id, sync);

  const target = path.resolve(sync.directory, name);
  const relative = path.relative(sync.directory, target);
  if (relative === "" || relative === ".." || relative.startsWith(`..${path.sep}`) || path.isAbsolute(relative)) {
    consola.warn(`Ignoring data file with unsafe name from ${id}: ${name}`);
    addDataFileResult(id, sync, name, Promise.resolve("failed"));
    return;
  }

  addDataFileResult(id, sync, name, writeDataFile(target, contents).catch((error) => {
    consola.error(`Failed to write data file: ${target}`, error);
    return "failed";
  }));
};

// Writes `<target>.part`, then renames it to `target`. An existing file is not overwritten.
const writeDataFile = async (target, contents) => {
  if (await access(target).then(() => true, () => false)) return "skipped";
  await mkdir(path.dirname(target), { recursive: true });
  const partial = `${target}.part`;
  await writeFile(partial, contents, "utf8");
  await rename(partial, target);
  return "written";
};

const completeDataSync = async (id, error) => {
  const sync = dataSyncs.get(id);
  if (!sync) return;
  // Writes still in progress have one more timeout period to finish
  clearTimeout(sync.timer);
  sync.timer = setTimeout(() => finishDataSync(id, { status: "error", message: "Files were not written to the data directory in time" }, sync), DATA_SYNC_TIMEOUT_MS);

  const results = await Promise.all(sync.writes);
  if (error) {
    finishDataSync(id, { status: "error", message: `Device reported: ${error}` }, sync);
    return;
  }
  finishDataSync(id, {
    status: "synced",
    directory: sync.directory,
    written: results.filter((result) => result.status === "written").length,
    failed: results.filter((result) => result.status === "failed").map((result) => result.name),
  }, sync);
};

// Ends the device's current sync, or only `sync` when given: a sync that has already ended, or been replaced by a
// newer one, is left alone
const finishDataSync = (id, result, sync = dataSyncs.get(id)) => {
  if (!sync || dataSyncs.get(id) !== sync) return;
  clearTimeout(sync.timer);
  dataSyncs.delete(id);
  consola.info(`Sync from ${id} finished:`, result);
  sync.resolve(result);
};

// Opens the data directory setting in the file manager. The path is read here, not taken from the renderer.
ipcMain.handle("data-directory-open", async () => {
  const directory = (await loadSettings()).settings.dataDirectory;
  const error = await shell.openPath(directory);
  return error ? { status: "error", message: error } : { status: "opened" };
});

// ----- Protocol files -----

// Shows an open dialog starting in the protocol directory setting
ipcMain.handle("protocol-open", async () => {
  const { canceled, filePaths } = await dialog.showOpenDialog(mainWindow, {
    title: "Open Task Protocol",
    defaultPath: await prepareDirectory((await loadSettings()).settings.protocolDirectory),
    filters: [{ name: "Protocol", extensions: ["json"] }],
    properties: ["openFile"],
  });
  if (canceled || filePaths.length === 0) {
    return { status: "canceled" };
  }

  const filePath = filePaths[0];
  try {
    return { status: "opened", filePath, contents: await readFile(filePath, "utf8") };
  } catch (error) {
    consola.error(`Failed to open protocol: ${filePath}`, error);
    return { status: "error", filePath, message: error.message };
  }
});

// A file name alone starts in the protocol directory setting
ipcMain.handle("protocol-save", async (event, defaultPath, contents) => {
  const { canceled, filePath } = await dialog.showSaveDialog(mainWindow, {
    title: "Save Task Protocol",
    defaultPath: path.isAbsolute(defaultPath) ? defaultPath : path.join(await prepareDirectory((await loadSettings()).settings.protocolDirectory), defaultPath),
    filters: [{ name: "Protocol", extensions: ["json"] }],
  });
  if (canceled || !filePath) {
    return { status: "canceled" };
  }

  try {
    await writeFile(filePath, contents, "utf8");
    consola.success(`Saved protocol: ${filePath}`);
    return { status: "saved", filePath };
  } catch (error) {
    consola.error(`Failed to save protocol: ${filePath}`, error);
    return { status: "error", message: error.message };
  }
});

// ----- Statistics plots -----

const PNG_DATA_URL_PREFIX = "data:image/png;base64,";

// Opens a save dialog in the session's folder under the data directory setting. The folder is not created.
ipcMain.handle("plot-save", async (event, sessionPath, fileName, dataUrl) => {
  if (!dataUrl.startsWith(PNG_DATA_URL_PREFIX)) {
    return { status: "error", message: "The plot is not a PNG image" };
  }
  const { canceled, filePath } = await dialog.showSaveDialog(mainWindow, {
    title: "Save Plot",
    defaultPath: path.join((await loadSettings()).settings.dataDirectory, sessionPath, path.basename(fileName)),
    filters: [{ name: "PNG Image", extensions: ["png"] }],
  });
  if (canceled || !filePath) {
    return { status: "canceled" };
  }

  try {
    await writeFile(filePath, Buffer.from(dataUrl.slice(PNG_DATA_URL_PREFIX.length), "base64"));
    consola.success(`Saved plot: ${filePath}`);
    return { status: "saved", filePath };
  } catch (error) {
    consola.error(`Failed to save plot: ${filePath}`, error);
    return { status: "error", message: error.message };
  }
});

// ----- Stored files -----

// Writes a temporary file, then renames it over `filePath`
const writeFileAtomic = async (filePath, contents) => {
  const tempPath = `${filePath}.tmp`;
  await writeFile(tempPath, contents, "utf8");
  await rename(tempPath, filePath);
};

// Reads a JSON file and validates it against `schema`. An invalid file is renamed to `<file>.invalid-<timestamp>`.
const readJsonFile = async (filePath, schema) => {
  let contents;
  try {
    contents = await readFile(filePath, "utf8");
  } catch (error) {
    if (error.code === "ENOENT") return { status: "missing" };
    consola.error(`Failed to read: ${filePath}`, error);
    return { status: "error", message: error.message };
  }

  let parsed;
  try {
    parsed = schema.safeParse(JSON.parse(contents));
  } catch (error) {
    parsed = { success: false, error };
  }
  if (!parsed.success) {
    const backupPath = `${filePath}.invalid-${Date.now()}`;
    await rename(filePath, backupPath).catch(() => {});
    consola.error(`Invalid file, moved to: ${backupPath}`, parsed.error);
    return { status: "error", message: `${path.basename(filePath)} was invalid and has been moved to ${backupPath}` };
  }
  return { status: "loaded", data: parsed.data };
};

// Creates a directory before a dialog opens in it. A failure is logged and the dialog uses its default location.
const prepareDirectory = async (directory) => {
  await mkdir(directory, { recursive: true }).catch((error) => consola.warn(`Could not create directory: ${directory}`, error));
  return directory;
};

// ----- Settings -----
// Stored in `settings.json` in the user data folder

const settingsFilePath = () => path.join(app.getPath("userData"), "settings.json");

const defaultSettings = () => ({
  dataDirectory: path.join(app.getPath("documents"), "Behavior Box", "Data"),
  protocolDirectory: path.join(app.getPath("documents"), "Behavior Box", "Protocols"),
  // The same folder as `settings.json`
  devicesDirectory: app.getPath("userData"),
});

const absolutePath = z.string().refine((value) => path.isAbsolute(value), "Must be an absolute path");
const SettingsSchema = z.object({
  dataDirectory: absolutePath,
  protocolDirectory: absolutePath,
  devicesDirectory: absolutePath,
});

// Read from disk on each call. Missing keys take their default values.
const loadSettings = async () => {
  const defaults = defaultSettings();
  const result = await readJsonFile(settingsFilePath(), SettingsSchema.partial());
  const loaded = { settings: { ...defaults, ...result.data }, defaults };
  return result.status === "error" ? { status: "error", message: result.message, ...loaded } : { status: "loaded", ...loaded };
};

ipcMain.handle("settings-load", () => loadSettings());

ipcMain.handle("settings-save", async (event, updated) => {
  const parsed = SettingsSchema.safeParse(updated);
  if (!parsed.success) {
    consola.error("Refusing to save invalid settings", parsed.error);
    return { status: "error", message: z.prettifyError(parsed.error) };
  }

  const previous = (await loadSettings()).settings;
  if (parsed.data.devicesDirectory !== previous.devicesDirectory) {
    // Rejected while connected: the renderer reloads the device list after the move
    if (connectedDevices.size > 0) {
      return { status: "error", message: "Disconnect all devices before changing the devices directory" };
    }

    // Copies `devices.json` and leaves the old file in place. A devices file already in the new directory is kept.
    try {
      await mkdir(parsed.data.devicesDirectory, { recursive: true });
      await copyFile(devicesFilePath(previous), devicesFilePath(parsed.data), constants.COPYFILE_EXCL);
    } catch (error) {
      // Nothing to copy, or the new directory already has a devices file
      if (error.code !== "ENOENT" && error.code !== "EEXIST") {
        consola.error(`Failed to copy devices to: ${parsed.data.devicesDirectory}`, error);
        return { status: "error", message: `Could not copy devices: ${error.message}` };
      }
    }
  }

  const filePath = settingsFilePath();
  try {
    await writeFileAtomic(filePath, JSON.stringify(parsed.data, null, 2));
    consola.success(`Saved settings: ${filePath}`);
    return { status: "saved" };
  } catch (error) {
    consola.error(`Failed to save settings: ${filePath}`, error);
    return { status: "error", message: error.message };
  }
});

// Shows a folder picker, resolving to `undefined` if it is canceled
ipcMain.handle("directory-choose", async (event, title, defaultPath) => {
  const { canceled, filePaths } = await dialog.showOpenDialog(mainWindow, {
    title,
    defaultPath,
    properties: ["openDirectory", "createDirectory"],
  });
  return canceled || filePaths.length === 0 ? undefined : filePaths[0];
});

// ----- Stored devices -----
// Only configuration is stored, connection status and version are runtime state

const devicesFilePath = (settings) => path.join(settings.devicesDirectory, "devices.json");

// Display setting ranges are checked in the renderer, see `src/lib/display.ts`
const DisplaySchema = z.object({ eye_distance_cm: z.number(), radius_deg: z.number() });
const DevicesFileSchema = z.object({
  devices: z.array(
    z.object({
      id: z.string().min(1),
      name: z.string().min(1),
      network: z.object({
        host: z.string().min(1),
        port: z.int().min(1).max(65535),
      }),
      // Optional, the renderer uses the defaults when absent
      displaySettings: z.object({
        left: DisplaySchema,
        right: DisplaySchema,
        brightness_percent: z.number(),
        border_width_deg: z.number(),
        border_color: z.enum(["black", "white"]),
      }).optional(),
    })
  ),
});

ipcMain.handle("devices-load", async () => {
  const result = await readJsonFile(devicesFilePath((await loadSettings()).settings), DevicesFileSchema);
  if (result.status === "error") return { status: "error", message: result.message, devices: [] };
  // No devices have been added yet
  if (result.status === "missing") return { status: "loaded", devices: [] };
  return { status: "loaded", devices: result.data.devices };
});

ipcMain.handle("devices-save", async (event, devices) => {
  const filePath = devicesFilePath((await loadSettings()).settings);
  const parsed = DevicesFileSchema.safeParse({ devices });
  if (!parsed.success) {
    consola.error("Refusing to save invalid devices", parsed.error);
    return { status: "error", message: z.prettifyError(parsed.error) };
  }

  try {
    await mkdir(path.dirname(filePath), { recursive: true });
    await writeFileAtomic(filePath, JSON.stringify(parsed.data, null, 2));
    return { status: "saved" };
  } catch (error) {
    consola.error(`Failed to save devices: ${filePath}`, error);
    return { status: "error", message: error.message };
  }
});

// ----- Updates -----

const LATEST_RELEASE_API_URL = "https://api.github.com/repos/Brain-Development-and-Disorders-Lab/bbox_controller/releases/latest";
const LATEST_RELEASE_PAGE_URL = "https://github.com/Brain-Development-and-Disorders-Lab/bbox_controller/releases/latest";
const UPDATE_CHECK_TIMEOUT_MS = 10000;

// Not strict: unknown fields are ignored. Tags are `v<version>`, e.g. `v1.4.0`.
const LatestReleaseSchema = z.object({ tag_name: z.string() });

// GitHub's latest release excludes drafts and pre-releases. Requests without a token are limited to 60 an hour for each
// IP address, shared by every dashboard behind the lab router.
ipcMain.handle("update-check", async () => {
  try {
    const response = await net.fetch(LATEST_RELEASE_API_URL, {
      headers: { Accept: "application/vnd.github+json", "X-GitHub-Api-Version": "2022-11-28" },
      signal: AbortSignal.timeout(UPDATE_CHECK_TIMEOUT_MS),
    });
    if (!response.ok) throw new Error(`GitHub responded with status ${response.status}`);
    const parsed = LatestReleaseSchema.safeParse(await response.json());
    const latestVersion = parsed.success ? semver.valid(semver.clean(parsed.data.tag_name)) : null;
    if (!latestVersion) throw new Error("The latest release has no valid version");
    return { status: "checked", latestVersion };
  } catch (error) {
    consola.warn(`Update check failed: ${error.message}`);
    return { status: "error", message: error.message };
  }
});

// The URL is fixed, nothing from the renderer or GitHub's response is opened
ipcMain.on("release-page-open", () => shell.openExternal(LATEST_RELEASE_PAGE_URL));

// ----- Window -----

const createWindow = () => {
  mainWindow = new BrowserWindow({
    width: 1000,
    height: 800,
    icon: path.join(import.meta.dirname, "icon.png"),
    webPreferences: {
      nodeIntegration: false,
      contextIsolation: true,
      preload: path.join(import.meta.dirname, "preload.js"),
    },
  });

  if (process.env.NODE_ENV === "development") {
    mainWindow.loadURL("http://localhost:5173");
    mainWindow.webContents.openDevTools();
  } else {
    mainWindow.loadFile(path.join(import.meta.dirname, "dist/index.html"));
  }
  mainWindow.on("closed", () => (mainWindow = null));
};

app.whenReady().then(() => {
  // Dock icon for unpackaged macOS runs
  if (process.platform === "darwin" && !app.isPackaged) app.dock.setIcon(path.join(import.meta.dirname, "icon-mac.png"));
  createWindow();
  app.on("activate", () => {
    if (BrowserWindow.getAllWindows().length === 0) createWindow();
  });
});

app.on("window-all-closed", () => {
  if (process.platform !== "darwin") app.quit();
});
