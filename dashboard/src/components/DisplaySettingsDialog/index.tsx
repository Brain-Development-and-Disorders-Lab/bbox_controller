// React
import { useEffect, useState } from "react";

// Blueprint components
import { Button, Dialog, DialogBody, DialogFooter } from "@blueprintjs/core";

// Custom types
import { DisplaySettings, DisplaySettingsDialogProps } from "../../../types";

// Display settings
import { DEFAULT_DISPLAY_SETTINGS, DISPLAY_SETTING_RANGES, displayReadouts, displaySettingsErrors, maxSwingPercent } from "../../lib/display";

const ROW_STYLE = { display: "flex", flexDirection: "row", gap: "8px", alignItems: "center", justifyContent: "space-between" } as const;
const SIDES = [["left", "Left"], ["right", "Right"]] as const;

// Grating display settings of one device, with each display's sizes
const DisplaySettingsDialog = (props: DisplaySettingsDialogProps) => {
  // The settings as edited since the dialog opened
  const [draft, setDraft] = useState<DisplaySettings>(props.settings);
  useEffect(() => {
    if (props.isOpen) setDraft(props.settings);
  }, [props.isOpen, props.settings]);

  const errors = displaySettingsErrors(draft);
  const readouts = SIDES.map(([side]) => displayReadouts(draft[side], draft.border_width_deg));

  // An empty input becomes `NaN`, which is reported as an error
  const numberInput = (key: keyof typeof DISPLAY_SETTING_RANGES, value: number, update: (value: number) => DisplaySettings) => {
    const { unit, min, max } = DISPLAY_SETTING_RANGES[key];
    return (
      <div style={{ display: "flex", flexDirection: "row", gap: "4px", alignItems: "center" }}>
        <input type={"number"} min={min} max={max} step={"any"} style={{ width: "60px" }} disabled={props.isLocked} value={Number.isNaN(value) ? "" : value} onChange={(event) => setDraft(update(parseFloat(event.target.value)))} />
        <p style={{ marginBottom: "0px", width: "16px" }}>{unit}</p>
      </div>
    );
  };

  const handleSaveClick = () => {
    props.onSave(draft);
    props.onClose();
  };

  return (
    <Dialog title={"Display Settings"} icon={"presentation"} isOpen={props.isOpen} onClose={props.onClose} style={{ width: "560px" }}>
      <DialogBody style={{ display: "flex", flexDirection: "column", gap: "12px" }}>
        <div style={{ display: "flex", flexDirection: "column", gap: "4px" }}>
          <div style={ROW_STYLE}>
            <p style={{ marginBottom: "0px" }}>{DISPLAY_SETTING_RANGES.brightness_percent.label}:</p>
            {numberInput("brightness_percent", draft.brightness_percent, (value) => ({ ...draft, brightness_percent: value }))}
          </div>
          <div style={ROW_STYLE}>
            <p style={{ marginBottom: "0px" }}>{DISPLAY_SETTING_RANGES.border_width_deg.label}:</p>
            {numberInput("border_width_deg", draft.border_width_deg, (value) => ({ ...draft, border_width_deg: value }))}
          </div>
          <div style={ROW_STYLE}>
            <p style={{ marginBottom: "0px" }}>Border Color:</p>
            <select value={draft.border_color} disabled={props.isLocked} onChange={(event) => setDraft({ ...draft, border_color: event.target.value as DisplaySettings["border_color"] })}>
              <option value={"black"}>Black</option>
              <option value={"white"}>White</option>
            </select>
          </div>
          <div style={ROW_STYLE}>
            <p style={{ marginBottom: "0px" }}>Maximum Grating Swing:</p>
            <p style={{ marginBottom: "0px", fontWeight: "bold" }}>±{maxSwingPercent(draft.brightness_percent).toFixed(1)}%</p>
          </div>
        </div>

        <div style={{ display: "grid", gridTemplateColumns: "auto 1fr 1fr", columnGap: "16px", rowGap: "4px", alignItems: "center" }}>
          <span />
          {SIDES.map(([side, label]) => <p key={side} style={{ marginBottom: "0px", fontWeight: "bold" }}>{label} Display</p>)}

          <p style={{ marginBottom: "0px" }}>{DISPLAY_SETTING_RANGES.eye_distance_cm.label}</p>
          {SIDES.map(([side]) => (
            <div key={side}>{numberInput("eye_distance_cm", draft[side].eye_distance_cm, (value) => ({ ...draft, [side]: { ...draft[side], eye_distance_cm: value } }))}</div>
          ))}

          <p style={{ marginBottom: "0px" }}>{DISPLAY_SETTING_RANGES.radius_deg.label}</p>
          {SIDES.map(([side]) => (
            <div key={side}>{numberInput("radius_deg", draft[side].radius_deg, (value) => ({ ...draft, [side]: { ...draft[side], radius_deg: value } }))}</div>
          ))}

          <p style={{ marginBottom: "0px" }}>Pixels per Degree</p>
          {readouts.map((readout, index) => <p key={index} style={{ marginBottom: "0px" }}>{readout.pxPerDeg.toFixed(1)}</p>)}

          <p style={{ marginBottom: "0px" }}>Circle Diameter</p>
          {readouts.map((readout, index) => <p key={index} style={{ marginBottom: "0px" }}>{readout.diameterCm.toFixed(1)} cm ({Math.round(readout.diameterPx)} px)</p>)}

          <p style={{ marginBottom: "0px" }}>Maximum Radius</p>
          {readouts.map((readout, index) => <p key={index} style={{ marginBottom: "0px" }}>{readout.maxRadiusDeg.toFixed(1)}°</p>)}
        </div>

        {errors.map((error) => <p key={error} style={{ marginBottom: "0px", fontSize: "12px", color: "red" }}>{error}</p>)}
        {props.isLocked && <small className={"bp6-text-muted"}>Read-only while a session is running</small>}
      </DialogBody>
      <DialogFooter
        actions={
          <div>
            <Button intent={"danger"} icon={"cross-circle"} text={"Cancel"} onClick={props.onClose} />
            <Button intent={"success"} icon={"floppy-disk"} text={"Save"} disabled={props.isLocked || errors.length > 0} onClick={handleSaveClick} />
          </div>
        }
      >
        <Button variant={"minimal"} icon={"reset"} text={"Reset to Defaults"} disabled={props.isLocked} onClick={() => setDraft(DEFAULT_DISPLAY_SETTINGS)} />
      </DialogFooter>
    </Dialog>
  );
};

export default DisplaySettingsDialog;
