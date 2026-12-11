const { contextBridge, ipcRenderer } = require("electron");

// Registers a listener on `channel` and returns a function that removes it
const subscribe = (channel, callback) => {
  const listener = (_event, payload) => callback(payload);
  ipcRenderer.on(channel, listener);
  return () => ipcRenderer.removeListener(channel, listener);
};

contextBridge.exposeInMainWorld("dashboardAPI", {
  deviceConnect: (device) => ipcRenderer.send("device-connect", device),
  deviceDisconnect: (device) => ipcRenderer.send("device-disconnect", device),
  deviceCommand: (device, command) => ipcRenderer.send("device-command", device, command),
  deviceDataSync: (device) => ipcRenderer.invoke("device-data-sync", device),
  dataDirectoryOpen: () => ipcRenderer.invoke("data-directory-open"),
  devicesLoad: () => ipcRenderer.invoke("devices-load"),
  devicesSave: (devices) => ipcRenderer.invoke("devices-save", devices),
  protocolOpen: () => ipcRenderer.invoke("protocol-open"),
  protocolSave: (defaultPath, contents) => ipcRenderer.invoke("protocol-save", defaultPath, contents),
  settingsLoad: () => ipcRenderer.invoke("settings-load"),
  settingsSave: (settings) => ipcRenderer.invoke("settings-save", settings),
  directoryChoose: (title, defaultPath) => ipcRenderer.invoke("directory-choose", title, defaultPath),
  plotSave: (sessionPath, fileName, dataUrl) => ipcRenderer.invoke("plot-save", sessionPath, fileName, dataUrl),
  updateCheck: () => ipcRenderer.invoke("update-check"),
  releasePageOpen: () => ipcRenderer.send("release-page-open"),
  onDeviceUpdate: (callback) => subscribe("device-update", callback),
  onDeviceInfo: (callback) => subscribe("device-info", callback),
  onDeviceLog: (callback) => subscribe("device-log", callback),
  onDeviceTestState: (callback) => subscribe("device-test-state", callback),
  onDeviceInputState: (callback) => subscribe("device-input-state", callback),
  onDeviceSessionState: (callback) => subscribe("device-session-state", callback),
  onDeviceTrialRecord: (callback) => subscribe("device-trial-record", callback),
  onDeviceDataSyncProgress: (callback) => subscribe("device-data-sync-progress", callback),
});
