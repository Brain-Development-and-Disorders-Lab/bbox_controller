// React
import { useEffect, useState } from "react";

// Blueprint components
import { Button, Dialog, DialogBody, DialogFooter } from "@blueprintjs/core";

// Custom components
import ErrorCallout from "../ErrorCallout";

// Custom types
import { Settings, SettingsDialogProps } from "../../../types";

// Rows of the dialog, in display order
const DIRECTORY_SETTINGS: { key: keyof Settings; label: string; description: string }[] = [
  { key: "dataDirectory", label: "Data Directory", description: "Experiment data will be saved to this folder" },
  { key: "protocolDirectory", label: "Protocol Directory", description: "Protocol files will be saved to this folder" },
  { key: "devicesDirectory", label: "Devices Directory", description: "The device list will be saved to this folder" },
];

const SettingsDialog = (props: SettingsDialogProps) => {
  // Settings as stored when the dialog opened, and as edited since
  const [stored, setStored] = useState<Settings>();
  const [draft, setDraft] = useState<Settings>();
  const [defaults, setDefaults] = useState<Settings>();

  // Load and save state
  const [isSaving, setIsSaving] = useState(false);
  const [errors, setErrors] = useState<string[]>([]);

  // Reload each time the dialog opens, so it always starts from the stored settings
  useEffect(() => {
    if (!props.isOpen) return;
    setErrors([]);
    window.dashboardAPI.settingsLoad().then((result) => {
      setStored(result.settings);
      setDraft(result.settings);
      setDefaults(result.defaults);
      if (result.status === "error") setErrors([result.message]);
    });
  }, [props.isOpen]);

  const isLocked = (key: keyof Settings) => key === "devicesDirectory" && props.isDevicesDirectoryLocked;

  const handleChooseClick = async (key: keyof Settings, label: string) => {
    if (!draft) return;
    const directory = await window.dashboardAPI.directoryChoose(`Choose ${label}`, draft[key]);
    if (directory) setDraft((current) => current && { ...current, [key]: directory });
  };

  // Leaves a locked setting as stored, the main process would refuse the change
  const handleResetClick = () => {
    if (!defaults || !stored) return;
    setDraft(props.isDevicesDirectoryLocked ? { ...defaults, devicesDirectory: stored.devicesDirectory } : defaults);
  };

  // Stays open if the save fails
  const handleSaveClick = async () => {
    if (!draft || !stored) return;
    setIsSaving(true);
    const result = await window.dashboardAPI.settingsSave(draft);
    setIsSaving(false);

    if (result.status === "error") {
      setErrors([`Could not save settings: ${result.message}`]);
      return;
    }
    props.onSave(draft, stored);
    props.onClose();
  };

  return (
    <Dialog title={"Settings"} icon={"cog"} isOpen={props.isOpen} onClose={props.onClose} style={{ width: "560px" }}>
      <DialogBody style={{ display: "flex", flexDirection: "column", gap: "8px" }}>
        <ErrorCallout title={"Settings problem"} errors={errors} />
        {DIRECTORY_SETTINGS.map(({ key, label, description }) => (
          <div key={key} style={{ display: "flex", flexDirection: "column", gap: "4px" }}>
            <p style={{ marginBottom: "0px", fontWeight: "bold" }}>{label}:</p>
            <div style={{ display: "flex", flexDirection: "row", gap: "8px", alignItems: "center" }}>
              <input type={"text"} style={{ flex: 1, minWidth: "0px", fontFamily: "monospace" }} value={draft?.[key] ?? ""} title={draft?.[key]} readOnly />
              <Button icon={"folder-open"} text={"Choose..."} disabled={!draft || isLocked(key)} onClick={() => handleChooseClick(key, label)} />
            </div>
            <small className={"bp6-text-muted"}>{isLocked(key) ? "Disconnect all devices to change this directory" : description}</small>
          </div>
        ))}
      </DialogBody>
      <DialogFooter
        actions={
          <div>
            <Button intent={"danger"} icon={"cross-circle"} text={"Cancel"} disabled={isSaving} onClick={props.onClose} />
            <Button intent={"success"} icon={"floppy-disk"} text={"Save"} loading={isSaving} disabled={!draft} onClick={handleSaveClick} />
          </div>
        }
      >
        <Button variant={"minimal"} icon={"reset"} text={"Reset to Defaults"} disabled={!defaults || isSaving} onClick={handleResetClick} />
      </DialogFooter>
    </Dialog>
  );
};

export default SettingsDialog;
