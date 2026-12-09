// React
import { useEffect, useState } from "react";

// Blueprint components
import { Button, Card, Checkbox, Colors, Dialog, DialogBody, DialogFooter, Menu, MenuDivider, MenuItem, PopoverNext } from "@blueprintjs/core";

// Custom components
import EmptyState from "../EmptyState";
import ErrorCallout from "../ErrorCallout";
import ProtocolParameterList from "../ProtocolParameterList";
import ProtocolTimeline from "../ProtocolTimeline";

// Custom types
import { Protocol, ProtocolEditDialogProps, ProtocolParameters, TimelineItem, TrainingParameters } from "../../../types";

// Protocol format
import {
  INTERVAL_DESCRIPTION,
  TRAINING_PARAMETER_KEYS,
  TRAINING_STAGES,
  createIntervalTrial,
  createProtocol,
  createTrainingTrial,
  formatStage,
  intervalDurationWarning,
  protocolFileName,
  serializeProtocol,
  timelineItemLabel,
  timelineItemWarnings,
  trialParameterWarnings,
  validateProtocol,
} from "../../lib/protocol";

// Menu entry showing a timeline component and its description
const ComponentMenuText = (props: { title: string; description: string }) => (
  <div>
    <div>{props.title}</div>
    <small className={"bp6-text-muted"}>{props.description}</small>
  </div>
);

const ProtocolEditDialog = (props: ProtocolEditDialogProps) => {
  const isCreating = props.loaded === undefined;

  // The protocol being edited and the selected timeline item
  const [draft, setDraft] = useState<Protocol>(() => createProtocol(""));
  const [selectedIndex, setSelectedIndex] = useState(-1);
  const items = draft.timeline.items;
  const selectedItem: TimelineItem | undefined = items[selectedIndex];
  const durationWarning = selectedItem?.type === "interval" ? intervalDurationWarning(draft.parameters, selectedItem.duration_ms) : undefined;

  // Save state
  const [isSaving, setIsSaving] = useState(false);
  const [saveErrors, setSaveErrors] = useState<string[]>([]);

  // Starts from the loaded protocol or a new one each time the dialog opens
  useEffect(() => {
    if (props.isOpen) {
      setDraft(props.loaded?.protocol ?? createProtocol(""));
      setSelectedIndex(-1);
      setSaveErrors([]);
    }
  }, [props.isOpen, props.loaded]);

  const setName = (name: string) => setDraft((current) => ({ ...current, metadata: { ...current.metadata, name } }));
  const setLoop = (loop: boolean) => setDraft((current) => ({ ...current, timeline: { ...current.timeline, loop } }));
  const setItems = (updated: TimelineItem[]) => setDraft((current) => ({ ...current, timeline: { ...current.timeline, items: updated } }));
  const setParameter = (key: keyof ProtocolParameters, value: number | undefined) => {
    setDraft((current) => ({ ...current, parameters: { ...current.parameters, [key]: value ?? NaN } }));
  };

  // Edits default to the file they were loaded from. Stays open if the save fails or is canceled.
  const handleSaveClick = async () => {
    const result = validateProtocol(draft);
    if (!result.success) {
      setSaveErrors(result.errors);
      return;
    }

    setIsSaving(true);
    const defaultPath = props.loaded?.filePath ?? protocolFileName(result.protocol.metadata.name);
    const saved = await window.dashboardAPI.protocolSave(defaultPath, serializeProtocol(result.protocol));
    setIsSaving(false);

    if (saved.status === "error") {
      setSaveErrors([`Could not save file: ${saved.message}`]);
    } else if (saved.status === "saved") {
      props.onSave({ filePath: saved.filePath, protocol: result.protocol });
      props.onClose();
    }
  };

  // Swaps the selected item with the item `offset` places away
  const handleTrialMove = (offset: number) => {
    const target = selectedIndex + offset;
    if (target < 0 || target >= items.length) return;

    const updated = [...items];
    [updated[selectedIndex], updated[target]] = [updated[target], updated[selectedIndex]];
    setItems(updated);
    setSelectedIndex(target);
  };

  // Inserts after the selected item
  const handleTrialAdd = (item: TimelineItem) => {
    const index = selectedIndex < 0 ? items.length : selectedIndex + 1;
    setItems([...items.slice(0, index), item, ...items.slice(index)]);
    setSelectedIndex(index);
  };

  const handleTrialChange = (changes: Partial<TimelineItem>) => {
    setItems(items.map((item, index) => (index === selectedIndex ? ({ ...item, ...changes } as TimelineItem) : item)));
  };

  // Sets or, with `undefined`, removes a training trial's override of a protocol parameter
  const handleTrialParameterChange = (key: keyof TrainingParameters, value: number | undefined) => {
    if (selectedItem?.type !== "training") return;
    const parameters: Partial<TrainingParameters> = { ...selectedItem.parameters, [key]: value };
    if (value === undefined) delete parameters[key];
    handleTrialChange({ parameters: Object.keys(parameters).length > 0 ? parameters : undefined });
  };

  const handleTrialRemove = () => {
    setItems(items.filter((_item, index) => index !== selectedIndex));
    setSelectedIndex(-1);
  };

  return (
    <Dialog title={`${isCreating ? "Create" : "Edit"} Task Protocol`} icon={isCreating ? "add" : "edit"} isOpen={props.isOpen} style={{ width: "680px" }}>
      <DialogBody style={{ display: "flex", flexDirection: "column", gap: "8px", padding: "8px" }}>
        <div style={{ display: "flex", flexDirection: "row", gap: "4px", flexWrap: "wrap", alignItems: "center", justifyContent: "space-between" }}>
          <p style={{ marginBottom: "0px", fontWeight: "bold" }}>Protocol Name:</p>
          <input type={"text"} style={{ width: "520px" }} value={draft.metadata.name} placeholder={"Specify a Protocol name"} onChange={(event) => setName(event.target.value)} />
        </div>
        <ErrorCallout title={"Protocol not saved"} errors={saveErrors} />
        <div style={{ display: "flex", flexDirection: "row", gap: "8px", flexWrap: "nowrap", alignItems: "flex-start" }}>
          <div style={{ display: "flex", flexDirection: "column", flex: "1", minWidth: "0px", gap: "8px" }}>
            <div style={{ display: "flex", flexDirection: "row", gap: "8px", alignItems: "center", justifyContent: "space-between" }}>
              <p style={{ marginBottom: "0px", fontWeight: "bold" }}>Protocol Timeline</p>
              <PopoverNext
                placement={"bottom-end"}
                content={
                  <Menu>
                    <MenuItem icon={"stopwatch"} multiline text={<ComponentMenuText title={"Interval"} description={INTERVAL_DESCRIPTION} />} onClick={() => handleTrialAdd(createIntervalTrial(items, draft.parameters))} />
                    <MenuDivider title={"Training"} />
                    {TRAINING_STAGES.map(({ stage, description }) => (
                      <MenuItem key={stage} icon={"lab-test"} multiline text={<ComponentMenuText title={`Stage ${formatStage(stage)}`} description={description} />} onClick={() => handleTrialAdd(createTrainingTrial(stage, items))} />
                    ))}
                  </Menu>
                }
              >
                <Button intent={"success"} icon={"add"} size={"small"} text={"Add Trial"} />
              </PopoverNext>
            </div>
            <ProtocolTimeline items={items} warnings={items.map((item) => timelineItemWarnings(draft.parameters, item))} selectedIndex={selectedIndex} onSelect={setSelectedIndex} />
            <p style={{ marginBottom: "0px", fontWeight: "bold" }}>Trial Settings</p>
            <Card style={{ display: "flex", flexDirection: "column", gap: "8px", padding: "8px" }}>
              {selectedItem ? (
                <>
                  <div style={{ display: "flex", flexDirection: "row", gap: "8px", alignItems: "center", justifyContent: "space-between" }}>
                    <p style={{ marginBottom: "0px", fontWeight: "bold" }}>Edit Trial {timelineItemLabel(selectedItem)}</p>
                    <div style={{ display: "flex", flexDirection: "row", gap: "4px" }}>
                      <Button icon={"caret-up"} size={"small"} title={"Move up"} disabled={selectedIndex <= 0} onClick={() => handleTrialMove(-1)} />
                      <Button icon={"caret-down"} size={"small"} title={"Move down"} disabled={selectedIndex >= items.length - 1} onClick={() => handleTrialMove(1)} />
                      <Button intent={"danger"} icon={"trash"} size={"small"} title={"Remove"} onClick={handleTrialRemove} />
                    </div>
                  </div>
                  <div style={{ display: "flex", flexDirection: "column", gap: "4px" }}>
                    <p style={{ marginBottom: "0px" }}>Description</p>
                    <textarea rows={2} style={{ resize: "vertical" }} value={selectedItem.description ?? ""} onChange={(event) => handleTrialChange({ description: event.target.value })} />
                  </div>
                  {/* Parameters for Interval-type trials */}
                  {selectedItem.type === "interval" && (
                    <div style={{ display: "flex", flexDirection: "column", gap: "2px" }}>
                      <div style={{ display: "flex", flexDirection: "row", gap: "8px", alignItems: "center", justifyContent: "space-between" }}>
                        <p style={{ marginBottom: "0px" }}>Duration</p>
                        <div style={{ display: "flex", flexDirection: "row", gap: "4px", alignItems: "center" }}>
                          <input
                            type={"number"}
                            min={0}
                            style={{ width: "80px", outline: durationWarning ? `1px solid ${Colors.ORANGE3}` : undefined }}
                            value={Number.isNaN(selectedItem.duration_ms) ? "" : selectedItem.duration_ms}
                            onChange={(event) => handleTrialChange({ duration_ms: parseInt(event.target.value) })}
                          />
                          <p style={{ marginBottom: "0px" }}>ms</p>
                        </div>
                      </div>
                      {durationWarning && <small style={{ color: Colors.ORANGE2, textAlign: "right" }}>{durationWarning}</small>}
                    </div>
                  )}
                  {/* Parameters for Training-type trials */}
                  {selectedItem.type === "training" && (
                    <div style={{ display: "flex", flexDirection: "column", gap: "4px" }}>
                      <p style={{ marginBottom: "0px" }}>Parameters</p>
                      <ProtocolParameterList
                        parameters={selectedItem.parameters ?? {}}
                        keys={TRAINING_PARAMETER_KEYS}
                        defaults={draft.parameters}
                        warnings={trialParameterWarnings(draft.parameters, selectedItem.parameters)}
                        onChange={handleTrialParameterChange}
                      />
                    </div>
                  )}
                  <div style={{ display: "flex", flexDirection: "row", gap: "8px", alignItems: "center", justifyContent: "space-between" }}>
                    <p style={{ marginBottom: "0px" }}>Repeat</p>
                    <div style={{ display: "flex", flexDirection: "row", gap: "4px", alignItems: "center" }}>
                      <input type={"number"} min={1} style={{ width: "80px" }} value={Number.isNaN(selectedItem.repeat) ? "" : selectedItem.repeat} onChange={(event) => handleTrialChange({ repeat: parseInt(event.target.value) })} />
                      <p style={{ marginBottom: "0px" }}>times</p>
                    </div>
                  </div>
                </>
              ) : (
                <EmptyState icon={"select"} message={"Select a Trial to edit its settings."} />
              )}
            </Card>
            <Checkbox style={{ marginBottom: "0px" }} label={"Loop Protocol Timeline"} checked={draft.timeline.loop} onChange={(event) => setLoop(event.currentTarget.checked)} />
          </div>

          {/* Overall Protocol parameters */}
          <div style={{ display: "flex", flexDirection: "column", flex: "0 0 240px", gap: "8px" }}>
            <p style={{ marginBottom: "0px", fontWeight: "bold" }}>Protocol Parameters</p>
            <ProtocolParameterList parameters={draft.parameters} disabled={items.length === 0} onChange={setParameter} />
          </div>
        </div>
      </DialogBody>
      <DialogFooter
        actions={
          <div>
            <Button intent={"danger"} icon={"cross-circle"} text={"Cancel"} disabled={isSaving} onClick={props.onClose} />
            <Button intent={"success"} icon={"floppy-disk"} text={"Save"} loading={isSaving} disabled={draft.metadata.name.trim() === ""} onClick={handleSaveClick} />
          </div>
        }
      />
    </Dialog>
  );
};

export default ProtocolEditDialog;
