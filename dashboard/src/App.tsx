// React
import { useEffect, useRef, useState } from "react";

// Blueprint components
import { Button, Card, Colors, Icon, OverlayToaster, Tab, Tabs, Tag, Tooltip } from "@blueprintjs/core";
import { Cell, Column, SelectionModes, Table } from "@blueprintjs/table";

// Custom components
import DeviceEditDialog from "./components/DeviceEditDialog";
import DeviceTab from "./components/DeviceTab";
import EmptyState from "./components/EmptyState";
import LabeledRow from "./components/LabeledRow";
import SettingsDialog from "./components/SettingsDialog";
import UpdateStatus from "./components/UpdateStatus";

// Custom types
import { Device, DeviceEdit, DeviceUpdate, Settings, StoredDevice } from "../types";

// Utility functions
import { DEVICE_ICON, formatBytes, showToast } from "./lib/util";
import { DEFAULT_DISPLAY_SETTINGS } from "./lib/display";
import { DASHBOARD_VERSION, isSameVersion, VERSION_MISMATCH_TOOLTIP_WIDTH, versionMismatchMessage } from "./lib/version";

// Utility libraries
import _ from "lodash";
import { gt as isNewerVersion } from "semver";

// Stored devices have no runtime state until connected
const fromStoredDevice = (stored: StoredDevice): Device => ({
  ...stored,
  status: "disconnected",
  displaySettings: stored.displaySettings ?? DEFAULT_DISPLAY_SETTINGS,
});
const toStoredDevice = ({ id, name, network, displaySettings }: Device): StoredDevice => ({ id, name, network, displaySettings });

// Tab icon reflects the device state, pulsing while connecting or running a session
const tabIconStyle = (status: Device["status"], isRunning: boolean) => {
  if (status === "connected") return { color: Colors.GREEN3, className: isRunning ? "status-pulse" : undefined };
  if (status === "connecting") return { color: Colors.ORANGE3, className: "status-pulse" };
  return { color: Colors.RED3, className: undefined };
};

// How often GitHub is checked for a newer release, in addition to the check at startup
const UPDATE_CHECK_INTERVAL_MS = 6 * 60 * 60 * 1000;

const App = () => {
  // Single source of truth for device state, including connection status
  const [devices, setDevices] = useState<Device[]>([]);
  const [selectedDeviceId, setSelectedDeviceId] = useState<Device["id"]>();
  const selectedDevice: Device | undefined = devices.find((device) => device.id === selectedDeviceId) ?? devices[0];
  const isBusy = selectedDevice?.status === "connecting" || selectedDevice?.status === "disconnecting";

  // UI state
  // The edited device is a snapshot from when the dialog opened. It is kept while the dialog closes.
  const [deviceDialog, setDeviceDialog] = useState<{ isOpen: boolean; device?: Device }>({ isOpen: false });
  const [isSettingsOpen, setIsSettingsOpen] = useState(false);
  const toasterRef = useRef<OverlayToaster>(null);

  // The newest release when it is newer than this dashboard. A failed check keeps the previous result.
  const [updateVersion, setUpdateVersion] = useState<string>();
  useEffect(() => {
    const check = async () => {
      const result = await window.dashboardAPI.updateCheck();
      if (result.status === "checked") setUpdateVersion(isNewerVersion(result.latestVersion, DASHBOARD_VERSION) ? result.latestVersion : undefined);
    };
    check();
    const interval = setInterval(check, UPDATE_CHECK_INTERVAL_MS);
    return () => clearInterval(interval);
  }, []);

  // Devices with a file sync in progress
  const [syncingDeviceIds, setSyncingDeviceIds] = useState<Set<Device["id"]>>(new Set());

  // Devices with a session running
  const [runningDeviceIds, setRunningDeviceIds] = useState<Set<Device["id"]>>(new Set());
  useEffect(() => {
    return window.dashboardAPI.onDeviceSessionState((update) => {
      setRunningDeviceIds((current) => {
        const next = new Set(current);
        if (update.state === "running") next.add(update.id);
        else next.delete(update.id);
        return next;
      });
    });
  }, []);

  // Replaces every device. Valid only while all devices are disconnected.
  const loadDevices = async () => {
    const result = await window.dashboardAPI.devicesLoad();
    setDevices(result.devices.map(fromStoredDevice));
    if (result.status === "error") showToast(toasterRef.current, "danger", `Could not load devices: ${result.message}`);
  };

  // Runs once on mount. Settings are loaded first: the first read moves an invalid settings file aside, and only this
  // call reports that error. The main process then reads the devices directory setting itself.
  useEffect(() => {
    window.dashboardAPI.settingsLoad().then((result) => {
      if (result.status === "error") showToast(toasterRef.current, "danger", `Could not load settings, using defaults: ${result.message}`);
      loadDevices();
    });
  }, []);

  const storeDevices = async (updated: Device[]) => {
    const result = await window.dashboardAPI.devicesSave(updated.map(toStoredDevice));
    if (result.status === "error") showToast(toasterRef.current, "danger", `Could not save devices: ${result.message}`);
  };

  // Functional update: the IPC listener registered on mount closes over the initial state
  const setDeviceStatus = (id: Device["id"], status: Device["status"]) => {
    setDevices((current) => current.map((device) => device.id === id ? { ...device, status } : device));
  };

  // Device info is only current while connected
  useEffect(() => {
    return window.dashboardAPI.onDeviceInfo(({ id, info }) => {
      setDevices((current) => current.map((device) => device.id === id ? { ...device, info } : device));
    });
  }, []);

  useEffect(() => {
    return window.dashboardAPI.onDeviceUpdate((update: DeviceUpdate) => {
      const isDisconnected = update.status === "disconnected";
      setDevices((current) => current.map((device) => device.id === update.id ? { ...device, status: update.status, info: isDisconnected ? undefined : device.info } : device));
      // The device reports its session state again on the next connection
      if (isDisconnected) {
        setRunningDeviceIds((current) => {
          const next = new Set(current);
          next.delete(update.id);
          return next;
        });
      }
      if (update.error) {
        showToast(toasterRef.current, "danger", `Connection Error: ${update.error}`, 4000);
      } else if (update.status === "connected") {
        showToast(toasterRef.current, "success", "Successfully connected!", 2000);
      }
    });
  }, []);

  const handleConnectClick = (device: Device) => {
    setDeviceStatus(device.id, "connecting");
    window.dashboardAPI.deviceConnect(device);
  };

  const handleDisconnectClick = (device: Device) => {
    setDeviceStatus(device.id, "disconnecting");
    window.dashboardAPI.deviceDisconnect(device);
  };

  const handleSyncClick = async (device: Device) => {
    setSyncingDeviceIds((current) => new Set(current).add(device.id));
    const result = await window.dashboardAPI.deviceDataSync(device);
    setSyncingDeviceIds((current) => {
      const updated = new Set(current);
      updated.delete(device.id);
      return updated;
    });

    if (result.status === "error") {
      showToast(toasterRef.current, "danger", `Sync Failed: ${result.message}`);
    } else if (result.failed.length > 0) {
      showToast(toasterRef.current, "warning", `Synced ${result.written} files, but ${result.failed.length} could not be written: ${result.failed.join(", ")}`, 8000);
    } else {
      showToast(toasterRef.current, "success", result.written > 0 ? `Synced ${result.written} new files to ${result.directory}` : "No new files to sync", 4000);
    }
  };

  const handleDeviceEditClick = (rowIndex: number) => {
    setSelectedDeviceId(devices[rowIndex].id);
    setDeviceDialog({ isOpen: true, device: devices[rowIndex] });
  };

  const handleDeviceAddClick = () => {
    setDeviceDialog({ isOpen: true });
  };

  // Applies a change to the devices and stores the result
  const updateDevices = (update: (current: Device[]) => Device[]) => {
    setDevices(update);
    storeDevices(update(devices));
  };

  // Merges the edited fields, keeping the device's current status, info, and display settings
  const onDeviceSave = (saved: DeviceEdit) => {
    const isNew = !devices.some((device) => device.id === saved.id);
    updateDevices((current) => isNew
      ? [...current, fromStoredDevice(saved)]
      : current.map((device) => device.id === saved.id ? { ...device, ...saved } : device));
    if (isNew) setSelectedDeviceId(saved.id);
  };

  // Replaces the device's display settings, keeping its other fields
  const onDisplaySettingsSave = (id: Device["id"], displaySettings: Device["displaySettings"]) => {
    updateDevices((current) => current.map((device) => device.id === id ? { ...device, displaySettings } : device));
  };

  // Only disconnected devices can be edited
  const onDeviceRemove = (removed: Device) => {
    updateDevices((current) => current.filter((device) => device.id !== removed.id));
  };

  // The new devices directory can hold a different device list. Settings change it only while every device is disconnected.
  const onSettingsSave = (saved: Settings, previous: Settings) => {
    if (saved.devicesDirectory !== previous.devicesDirectory) loadDevices();
  };
  
  // Device table column widths
  const containerRef = useRef<HTMLDivElement>(null);
  const [columnWidths, setColumnWidths] = useState<number[]>([320, 180]);
  
  useEffect(() => {
    if (!containerRef.current) return;
    
    // Stretches the last column to fill the container. Observes once on mount and updates state only when the width changes.
    const observer = new ResizeObserver(([entry]) => {
      const containerWidth = entry.contentRect.width;
      setColumnWidths((prevWidths) => {
        const totalFixedWidth = prevWidths.slice(0, -1).reduce((a, b) => a + b, 0);
        const lastWidth = Math.max(containerWidth - totalFixedWidth - 16, 100);
        if (prevWidths[prevWidths.length - 1] === lastWidth) return prevWidths;

        const nextWidths = [...prevWidths];
        nextWidths[nextWidths.length - 1] = lastWidth;
        return nextWidths;
      });
    });

    observer.observe(containerRef.current);
    return () => observer.disconnect();
  }, []);

  const selectedRowClassName = (rowIndex: number) => {
    return devices[rowIndex].id === selectedDevice?.id ? "device-row-selected" : undefined;
  };

  const deviceNameCellRenderer = (rowIndex: number) => {
    const isSelected = devices[rowIndex].id === selectedDevice?.id;
    return (
      <Cell className={isSelected ? "device-row-selected device-row-accent" : undefined}>
        <div style={{ height: "48px", width: "100%", display: "flex", flexDirection: "row", flexWrap: "wrap", alignItems: "center", justifyContent: "space-between" }}>
          <div style={{ display: "flex", gap: "8px", alignItems: "center" }}>
            <Icon icon={DEVICE_ICON} />
            <p style={{ fontWeight: "bold", width: "auto" }}>{devices[rowIndex].name}</p>
          </div>
          <div style={{ display: "flex", gap: "8px", marginRight: "4px" }}>
            <Button size={"small"} intent={isSelected ? "primary" : "none"} icon={"select"} text={"Select"} active={isSelected} onClick={() => setSelectedDeviceId(devices[rowIndex].id)} />
            <Button size={"small"} intent={"none"} icon={"edit"} text={"Edit"} disabled={devices[rowIndex].status !== "disconnected"} onClick={() => handleDeviceEditClick(rowIndex)} />
          </div>
        </div>
      </Cell>
    );
  };

  const deviceStatusCellRenderer = (rowIndex: number) => {
    return (
      <Cell className={selectedRowClassName(rowIndex)} style={{ height: "100%", width: "100%", display: "flex", flexDirection: "row", flexWrap: "wrap", gap: "2px", alignItems: "center", justifyContent: "space-between"}} interactive={true}>
        <div style={{ height: "48px", width: "100%", display: "flex", flexDirection: "row", flexWrap: "wrap", alignItems: "center", justifyContent: "space-between" }}>
          <p style={{ fontWeight: "bold", color: devices[rowIndex].status === "connected" ? "green" : "red" }}>{_.capitalize(devices[rowIndex].status)}</p>
        </div>
      </Cell>
    );
  };
  
  return (
    <div style={{ width: "100%", height: "100vh", display: "flex", flexDirection: "row" }}>
      {/* Left: Device manager */}
      <div style={{ width: "30%", height: "100%", background: Colors.LIGHT_GRAY3 }}>
        <div style={{ padding: "10px", height: "100%", display: "flex", flexDirection: "column", gap: "10px" }}>
          <OverlayToaster ref={toasterRef} position={"bottom-right"} />

          <div style={{ display: "flex", flexDirection: "row", gap: "8px", flexWrap: "wrap", alignItems: "center", justifyContent: "space-between" }}>
            <p style={{ fontWeight: "bold", fontSize: "16px" }}>Devices</p>
            <div style={{ display: "flex", flexDirection: "row", gap: "8px" }}>
              <Button size={"small"} intent={"primary"} icon={"add"} text={"Add Device"} onClick={handleDeviceAddClick} />
              <Button size={"small"} intent={"none"} icon={"cog"} text={"Settings"} onClick={() => setIsSettingsOpen(true)} />
            </div>
          </div>

          {/* Devices table */}
          <div style={{ display: "flex", flexDirection: "column", maxHeight: "240px" }} ref={containerRef}>
            {devices.length > 0 ? (
              <Table numRows={devices.length} selectionModes={SelectionModes.NONE} enableRowHeader={false} enableRowResizing={false} enableColumnResizing={false} enableMultipleSelection={false} defaultRowHeight={48} defaultColumnWidth={120} columnWidths={columnWidths} cellRendererDependencies={[devices, selectedDevice?.id]}>
                <Column cellRenderer={deviceNameCellRenderer} name={"Name"} />
                <Column cellRenderer={deviceStatusCellRenderer} name={"Status"} />
              </Table>
            ) : (
              <Card style={{ padding: "8px" }}>
                <EmptyState icon={DEVICE_ICON} message={"No Devices Added"} />
              </Card>
            )}
          </div>
          
          {/* Device information */}
          <div style={{ display: "flex" }}>
            <Card style={{ width: "100%", padding: "8px", gap: "8px", display: "flex", flexDirection: "column" }}>
              <p style={{ fontWeight: "bold", fontSize: "14px" }}>Device Information</p>

              {selectedDevice ? (
                <>
                  <LabeledRow label={"Name:"} fontSize={"12px"}>
                    <p>{selectedDevice.name}</p>
                  </LabeledRow>
                  <LabeledRow label={"Network Address:"} fontSize={"12px"}>
                    <p>{selectedDevice.network.host}:{selectedDevice.network.port}</p>
                  </LabeledRow>
                  <LabeledRow label={"Status:"} fontSize={"12px"}>
                    <p style={{ color: selectedDevice.status === "connected" ? "green" : "red" }}>{_.capitalize(selectedDevice.status)}</p>
                  </LabeledRow>

                  {/* Reported by the device, only shown while connected */}
                  {selectedDevice.info && (
                    <LabeledRow label={"Software Version:"} fontSize={"12px"}>
                      <p>{selectedDevice.info.version}</p>
                      {!isSameVersion(selectedDevice.info) ? (
                        <Tooltip content={<div style={{ maxWidth: VERSION_MISMATCH_TOOLTIP_WIDTH }}>{versionMismatchMessage(selectedDevice.info)}</div>} placement={"top"}>
                          <Tag intent={"danger"} minimal>Version Mismatch</Tag>
                        </Tooltip>
                      ) : updateVersion && (
                        <Tag intent={"warning"} minimal>Update Available</Tag>
                      )}
                    </LabeledRow>
                  )}
                  {selectedDevice.info && [
                    ["Platform", selectedDevice.info.simulated ? "Simulated" : "Raspberry Pi"],
                    ["Hostname", selectedDevice.info.hostname],
                    ["Operating System", selectedDevice.info.os],
                    ["Running Since", new Date(selectedDevice.info.started_at).toLocaleString()],
                    ["Free Storage", formatBytes(selectedDevice.info.storage_free_bytes)],
                  ].map(([label, value]) => (
                    <LabeledRow key={label} label={`${label}:`} fontSize={"12px"}>
                      <p>{value}</p>
                    </LabeledRow>
                  ))}

                  {/* Device action buttons */}
                  <div style={{ display: "flex", flexDirection: "row", gap: "8px" }}>
                    <Button size={"small"} intent={"success"} icon={"play"} text={"Connect"} disabled={selectedDevice.status === "connected" || isBusy} onClick={() => handleConnectClick(selectedDevice)} />
                    <Button size={"small"} intent={"danger"} icon={"stop"} text={"Disconnect"} disabled={selectedDevice.status === "disconnected" || isBusy} onClick={() => handleDisconnectClick(selectedDevice)} />
                    <Button size={"small"} intent={"primary"} text={"Sync Data"} icon={"refresh"} loading={syncingDeviceIds.has(selectedDevice.id)} disabled={selectedDevice.status !== "connected"} onClick={() => handleSyncClick(selectedDevice)} />
                  </div>
                </>
              ) : (
                <EmptyState icon={"info-sign"} message={"No Device Selected"} />
              )}
            </Card>
          </div>
          
          <DeviceEditDialog
            isOpen={deviceDialog.isOpen}
            device={deviceDialog.device}
            devices={devices}
            onClose={() => setDeviceDialog((current) => ({ ...current, isOpen: false }))}
            onSave={onDeviceSave}
            onRemove={onDeviceRemove}
          />

          <SettingsDialog
            isOpen={isSettingsOpen}
            isDevicesDirectoryLocked={devices.some((device) => device.status !== "disconnected")}
            onClose={() => setIsSettingsOpen(false)}
            onSave={onSettingsSave}
          />

          {/* Dashboard version, at the bottom of the panel */}
          <div style={{ marginTop: "auto" }}>
            <UpdateStatus updateVersion={updateVersion} />
          </div>
        </div>
      </div>

      {/* Right: Device state */}
      <div style={{ width: "70%", height: "100%" }}>
        <div style={{ padding: "8px", width: "100%", height: "100%" }}>
          {devices.length > 0 ? (
          <Tabs id={"DeviceTabs"} className={"device-tabs"} selectedTabId={selectedDevice?.id} onChange={(id) => setSelectedDeviceId(String(id))} animate>
            {devices.map((device) => {
              const tabIcon = tabIconStyle(device.status, runningDeviceIds.has(device.id));
              return (
                <Tab
                  key={device.id}
                  id={device.id}
                  title={
                    <div style={{ display: "flex", gap: "8px", alignItems: "center" }}>
                      <Icon icon={DEVICE_ICON} />
                      {device.name}
                      <Icon icon={"offline"} color={tabIcon.color} className={tabIcon.className} />
                    </div>
                  }
                  panelClassName={"device-tab-panel"}
                  panel={<DeviceTab device={device} onDisplaySettingsSave={(displaySettings) => onDisplaySettingsSave(device.id, displaySettings)} />}
                />
              );
            })}
          </Tabs>
          ) : (
            <EmptyState icon={DEVICE_ICON} message={'Use "Add Device" to get started.'} />
          )}
        </div>
      </div>
    </div>
  );
};

export default App;
