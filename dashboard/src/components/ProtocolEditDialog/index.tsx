// React
import { ReactNode, useEffect, useState } from "react";

// Blueprint components
import { Button, Card, Checkbox, Colors, Dialog, DialogBody, DialogFooter, Icon, Menu, MenuItem, PopoverNext, SegmentedControl, Switch, Tag } from "@blueprintjs/core";

// Custom components
import DialogActions from "../DialogActions";
import DurationInput from "../DurationInput";
import ErrorCallout from "../ErrorCallout";
import StimulusPreview from "../StimulusPreview";

// Custom types
import { PhaseOutputs, Protocol, ProtocolEditDialogProps, Stage, StageErrorTimeout, StageResponse, StageReward } from "../../../types";

// Protocol format
import {
  LABELS,
  RESPONSE_OPTIONS,
  STAGE_PRESETS,
  STEPS,
  STIMULUS_OPTIONS,
  createProtocol,
  keepStimulusApplies,
  protocolFileName,
  serializeProtocol,
  stampProtocol,
  validateProtocol,
} from "../../lib/protocol";

// Utility libraries
import _ from "lodash";

// One phase of the trial, numbered in the order it runs. `control` is shown at the right of the header.
const Step = (props: { step: { number: string; title: string }; control?: ReactNode; children?: ReactNode }) => (
  <Card style={{ display: "flex", flexDirection: "column", gap: "8px", padding: "8px" }}>
    <div style={{ display: "flex", flexDirection: "row", gap: "8px", alignItems: "center", minHeight: "24px" }}>
      <Tag round intent={"primary"}>{props.step.number}</Tag>
      <span style={{ fontWeight: "bold" }}>{props.step.title}</span>
      {props.control && <div style={{ marginLeft: "auto" }}>{props.control}</div>}
    </div>
    {props.children}
  </Card>
);

const NextArrow = () => (
  <div style={{ display: "flex", justifyContent: "center" }}>
    <Icon icon={"arrow-down"} color={Colors.GRAY3} />
  </div>
);

const SettingRow = (props: { label: string; children: ReactNode }) => (
  <div style={{ display: "flex", flexDirection: "row", gap: "8px", alignItems: "center", justifyContent: "space-between", minHeight: "30px" }}>
    <p>{props.label}</p>
    {props.children}
  </div>
);

// A choice between a stage setting's options
const Choice = <Value extends string>(props: { label: string; options: { value: Value; label: string }[]; value: Value; onChange: (value: Value) => void }) => (
  <SettingRow label={props.label}>
    <SegmentedControl size={"small"} options={props.options} value={props.value} onValueChange={(value) => props.onChange(value as Value)} />
  </SettingRow>
);

// Checkboxes for the lights switched on for the length of a phase
const LightToggles = (props: { label: string; outputs: PhaseOutputs; onChange: (changes: Partial<PhaseOutputs>) => void }) => (
  <SettingRow label={props.label}>
    <div style={{ display: "flex", flexDirection: "row", gap: "12px" }}>
      <Checkbox label={LABELS.lever_lights} checked={props.outputs.lever_lights} onChange={(event) => props.onChange({ lever_lights: event.currentTarget.checked })} />
      <Checkbox label={LABELS.port_light} checked={props.outputs.port_light} onChange={(event) => props.onChange({ port_light: event.currentTarget.checked })} />
    </div>
  </SettingRow>
);

const ProtocolEditDialog = (props: ProtocolEditDialogProps) => {
  const isCreating = props.loaded === undefined;

  const [draft, setDraft] = useState<Protocol>(() => createProtocol(""));
  const { stimulus, response, reward } = draft.stage;
  const errorTimeout = draft.stage.error_timeout;

  // Save state
  const [isSaving, setIsSaving] = useState(false);
  const [saveErrors, setSaveErrors] = useState<string[]>([]);

  // Starts from the loaded protocol or a new one each time the dialog opens
  useEffect(() => {
    if (props.isOpen) {
      setDraft(props.loaded?.protocol ?? createProtocol(""));
      setSaveErrors([]);
    }
  }, [props.isOpen, props.loaded]);

  const setName = (name: string) => setDraft((current) => ({ ...current, metadata: { ...current.metadata, name } }));
  const setSessionDuration = (minutes: number) => setDraft((current) => ({ ...current, session_duration_min: minutes }));
  const updateStage = (update: (stage: Stage) => Partial<Stage>) => setDraft((current) => ({ ...current, stage: { ...current.stage, ...update(current.stage) } }));
  const setResponse = (changes: Partial<StageResponse>) => updateStage((stage) => ({ response: { ...stage.response, ...changes } }));
  const setReward = (changes: Partial<StageReward>) => updateStage((stage) => ({ reward: { ...stage.reward, ...changes } }));
  const setErrorTimeout = (changes: Partial<StageErrorTimeout>) => updateStage((stage) => ({ error_timeout: { ...stage.error_timeout, ...changes } }));

  // Replaces the stage, keeping the name and session duration
  const handlePresetClick = (stage: Stage) => setDraft((current) => ({ ...current, stage: _.cloneDeep(stage) }));

  // The close button cancels, except while saving
  const handleClose = () => {
    if (!isSaving) props.onClose();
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
    // The protocol loaded onto the device matches the saved file
    const protocol = stampProtocol(result.protocol);
    const saved = await window.dashboardAPI.protocolSave(defaultPath, serializeProtocol(protocol));
    setIsSaving(false);

    if (saved.status === "error") {
      setSaveErrors([`Could not save file: ${saved.message}`]);
    } else if (saved.status === "saved") {
      props.onSave({ filePath: saved.filePath, protocol });
      props.onClose();
    }
  };

  return (
    <Dialog title={`${isCreating ? "Create" : "Edit"} Task Protocol`} icon={isCreating ? "add" : "edit"} isOpen={props.isOpen} onClose={handleClose} style={{ width: "600px" }}>
      <DialogBody style={{ display: "flex", flexDirection: "column", gap: "8px", padding: "8px" }}>
        <div style={{ display: "flex", flexDirection: "row", gap: "8px", alignItems: "center" }}>
          <p style={{ fontWeight: "bold", whiteSpace: "nowrap" }}>Protocol Name:</p>
          <input type={"text"} style={{ flex: "1" }} value={draft.metadata.name} placeholder={"Specify a Protocol name"} onChange={(event) => setName(event.target.value)} />
        </div>
        <div style={{ display: "flex", flexDirection: "row", gap: "8px", alignItems: "center", justifyContent: "space-between" }}>
          <div style={{ display: "flex", flexDirection: "row", gap: "8px", alignItems: "center" }}>
            <p style={{ fontWeight: "bold", whiteSpace: "nowrap" }}>{LABELS.session_duration_min}:</p>
            <DurationInput value={draft.session_duration_min} unit={"min"} onChange={setSessionDuration} />
          </div>
          <div style={{ display: "flex", flexDirection: "row", gap: "8px", alignItems: "center" }}>
            <PopoverNext
              placement={"bottom-end"}
              content={
                <Menu>
                  {STAGE_PRESETS.map((entry) => (
                    <MenuItem key={entry.name} icon={"lab-test"} text={entry.name} onClick={() => handlePresetClick(entry.stage)} />
                  ))}
                </Menu>
              }
            >
              <Button icon={"lab-test"} size={"small"} text={"Load Preset"} endIcon={"caret-down"} style={{ whiteSpace: "nowrap" }} />
            </PopoverNext>
          </div>
        </div>
        <ErrorCallout title={"Protocol not saved"} errors={saveErrors} />

        <p style={{ fontWeight: "bold" }}>Trial</p>

        <Step step={STEPS.stimulus}>
          <Choice label={LABELS.stimulus} options={STIMULUS_OPTIONS} value={stimulus} onChange={(value) => updateStage(() => ({ stimulus: value }))} />
          <StimulusPreview stimulus={stimulus} accept={response.accept} />
        </Step>
        <NextArrow />

        <Step step={STEPS.response}>
          <Choice label={LABELS.accept} options={RESPONSE_OPTIONS} value={response.accept} onChange={(accept) => setResponse({ accept })} />
          {response.accept !== "none" && (
            <>
              <SettingRow label={LABELS.response_window_ms}>
                <DurationInput value={response.response_window_ms} unit={"ms"} unlimited onChange={(value) => setResponse({ response_window_ms: value })} />
              </SettingRow>
              <LightToggles label={LABELS.response_lights} outputs={response} onChange={setResponse} />
            </>
          )}
        </Step>
        <NextArrow />

        {/* Reward and error timeout are alternative outcomes, with no arrow between them */}
        <Step step={STEPS.reward}>
          <SettingRow label={LABELS.valve_time_ms}>
            <DurationInput value={reward.valve_time_ms} unit={"ms"} onChange={(value) => setReward({ valve_time_ms: value })} />
          </SettingRow>
          <SettingRow label={LABELS.retrieval_ms}>
            <DurationInput value={reward.retrieval_ms} unit={"ms"} unlimited onChange={(value) => setReward({ retrieval_ms: value })} />
          </SettingRow>
          <LightToggles label={LABELS.reward_lights} outputs={reward} onChange={setReward} />
          {keepStimulusApplies(draft.stage) && (
            <Checkbox
              label={LABELS.keep_stimulus}
              checked={reward.keep_stimulus}
              onChange={(event) => setReward({ keep_stimulus: event.currentTarget.checked })}
            />
          )}
        </Step>

        <Step
          step={STEPS.error_timeout}
          control={<Switch checked={errorTimeout.enabled} onChange={(event) => setErrorTimeout({ enabled: event.currentTarget.checked })} />}
        >
          {errorTimeout.enabled && (
            <SettingRow label={LABELS.duration_ms}>
              <DurationInput value={errorTimeout.duration_ms} unit={"ms"} onChange={(value) => setErrorTimeout({ duration_ms: value })} />
            </SettingRow>
          )}
        </Step>
        <NextArrow />

        <Step step={STEPS.inter_trial_interval}>
          <SettingRow label={LABELS.duration_ms}>
            <DurationInput value={draft.stage.inter_trial_interval_ms} unit={"ms"} onChange={(value) => updateStage(() => ({ inter_trial_interval_ms: value }))} />
          </SettingRow>
        </Step>
      </DialogBody>
      <DialogFooter
        actions={<DialogActions confirmText={"Save"} confirmIcon={"floppy-disk"} isBusy={isSaving} isConfirmDisabled={draft.metadata.name.trim() === ""} onCancel={props.onClose} onConfirm={handleSaveClick} />}
      />
    </Dialog>
  );
};

export default ProtocolEditDialog;
