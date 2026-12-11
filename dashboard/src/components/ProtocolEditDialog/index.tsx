// React
import { ReactNode, useEffect, useState } from "react";

// Blueprint components
import { Button, Card, Checkbox, Colors, Dialog, DialogBody, DialogFooter, Icon, Menu, MenuItem, PopoverNext, SegmentedControl, Switch, Tag } from "@blueprintjs/core";

// Custom components
import DialogActions from "../DialogActions";
import DurationInput from "../DurationInput";
import ErrorCallout from "../ErrorCallout";
import InfoTip from "../InfoTip";
import StimulusPreview from "../StimulusPreview";

// Custom types
import { PhaseOutputs, Protocol, ProtocolEditDialogProps, Stage, StageBiasCorrection, StageErrorTimeout, StageResponse, StageReward, StageStimulus } from "../../../types";

// Protocol format
import {
  HELP_MESSAGES,
  LABELS,
  RESPONSE_OPTIONS,
  STAGE_PRESETS,
  STEPS,
  STIMULUS_OPTIONS,
  DEFAULT_MAX_PRESSES,
  biasCorrectionApplies,
  correctLeverApplies,
  onlyCorrectLeverApplies,
  createProtocol,
  keepStimulusApplies,
  protocolFileName,
  serializeProtocol,
  stampProtocol,
  validateProtocol,
} from "../../lib/protocol";

// Utility functions
import { parseNumberInput } from "../../lib/util";

// Utility libraries
import _ from "lodash";

// One phase of the trial, numbered in the order it runs, with its description under the header if it has one. `control`
// is shown at the right of the header.
const Step = (props: { step: { number: string; title: string; description: string }; control?: ReactNode; children?: ReactNode }) => (
  <Card style={{ display: "flex", flexDirection: "column", gap: "8px", padding: "8px" }}>
    <div style={{ display: "flex", flexDirection: "row", gap: "8px", alignItems: "center", minHeight: "24px" }}>
      <Tag round intent={"primary"}>{props.step.number}</Tag>
      <span style={{ fontWeight: "bold" }}>{props.step.title}</span>
      {props.control && <div style={{ marginLeft: "auto" }}>{props.control}</div>}
    </div>
    {props.step.description.trim() !== "" && <p style={{ color: Colors.GRAY1, fontSize: "12px" }}>{props.step.description}</p>}
    {props.children}
  </Card>
);

const NextArrow = () => (
  <div style={{ display: "flex", justifyContent: "center" }}>
    <Icon icon={"arrow-down"} color={Colors.GRAY3} />
  </div>
);

// A label with its help icon, if it has a help message
const HelpLabel = (props: { help?: string; children: ReactNode }) => (
  <div style={{ display: "flex", flexDirection: "row", gap: "6px", alignItems: "center" }}>
    {props.children}
    {props.help !== undefined && <InfoTip message={props.help} />}
  </div>
);

const SettingRow = (props: { label: string; help?: string; children: ReactNode }) => (
  <div style={{ display: "flex", flexDirection: "row", gap: "8px", alignItems: "center", justifyContent: "space-between", minHeight: "30px" }}>
    <HelpLabel help={props.help}>
      <p>{props.label}</p>
    </HelpLabel>
    {props.children}
  </div>
);

// A checkbox with its help icon. The icon is outside the checkbox's label, so clicking it doesn't toggle the checkbox, and
// its message can still be read while the checkbox is disabled.
const HelpCheckbox = (props: { label: string; help?: string; checked: boolean; disabled?: boolean; onChange: (checked: boolean) => void }) => (
  <HelpLabel help={props.help}>
    <Checkbox
      label={props.label}
      checked={props.checked}
      disabled={props.disabled}
      style={{ margin: 0 }}
      onChange={(event) => props.onChange(event.currentTarget.checked)}
    />
  </HelpLabel>
);

// A choice between a stage setting's options
const Choice = <Value extends string>(props: { label: string; help?: string; options: { value: Value; label: string; disabled?: boolean }[]; value: Value; onChange: (value: Value) => void }) => (
  <SettingRow label={props.label} help={props.help}>
    <SegmentedControl size={"small"} options={props.options} value={props.value} onValueChange={(value) => props.onChange(value as Value)} />
  </SettingRow>
);

// Checkboxes for the lights switched on for the length of a phase
const LightToggles = (props: { label: string; help?: string; outputs: PhaseOutputs; onChange: (changes: Partial<PhaseOutputs>) => void }) => (
  <SettingRow label={props.label} help={props.help}>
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
  // The threshold is hidden while bias correction is off. Switching it off resets an invalid threshold, so it can't block
  // saving unseen.
  const switchedBiasCorrection = (correction: StageBiasCorrection, enabled: boolean): StageBiasCorrection => {
    const isValid = Number.isInteger(correction.max_presses) && correction.max_presses >= 1;
    return { enabled, max_presses: enabled || isValid ? correction.max_presses : DEFAULT_MAX_PRESSES };
  };
  // vertical_and_horizontal forces correct_lever and disables bias correction. Choosing none while correct_lever is set
  // switches to any_lever.
  const setStimulus = (stimulus: StageStimulus) =>
    updateStage((stage) => {
      let newAccept = stage.response.accept;
      if (stimulus === "vertical_and_horizontal") {
        newAccept = "correct_lever";
      } else if (!correctLeverApplies(stimulus) && stage.response.accept === "correct_lever") {
        newAccept = "any_lever";
      }
      const newBiasEnabled = stage.response.bias_correction.enabled && newAccept === "any_lever";
      return {
        stimulus,
        response: {
          ...stage.response,
          accept: newAccept,
          bias_correction: switchedBiasCorrection(stage.response.bias_correction, newBiasEnabled),
        },
      };
    });
  // Bias correction requires either lever, and is switched off when another response is chosen
  const setAccept = (accept: StageResponse["accept"]) =>
    updateStage((stage) => ({
      response: {
        ...stage.response,
        accept,
        bias_correction: switchedBiasCorrection(stage.response.bias_correction, accept === "any_lever" && stage.response.bias_correction.enabled),
      },
    }));
  const setBiasCorrectionEnabled = (enabled: boolean) =>
    updateStage((stage) => ({ response: { ...stage.response, bias_correction: switchedBiasCorrection(stage.response.bias_correction, enabled) } }));
  const setMaxPresses = (max_presses: number) =>
    updateStage((stage) => ({ response: { ...stage.response, bias_correction: { ...stage.response.bias_correction, max_presses } } }));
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
            <Button icon={"lab-test"} size={"small"} text={"Presets"} endIcon={"caret-down"} style={{ whiteSpace: "nowrap" }} />
          </PopoverNext>
        </div>
        <div style={{ display: "flex", flexDirection: "row", gap: "8px", alignItems: "center", justifyContent: "space-between" }}>
          <div style={{ display: "flex", flexDirection: "row", gap: "8px", alignItems: "center" }}>
            <p style={{ fontWeight: "bold", whiteSpace: "nowrap" }}>{LABELS.session_duration_min}:</p>
            <DurationInput value={draft.session_duration_min} unit={"min"} onChange={setSessionDuration} />
          </div>
        </div>
        <ErrorCallout title={"Protocol not saved"} errors={saveErrors} />

        <p style={{ fontWeight: "bold" }}>Trial Design</p>

        <Step step={STEPS.stimulus}>
          <Choice label={LABELS.stimulus} help={HELP_MESSAGES.stimulus} options={STIMULUS_OPTIONS} value={stimulus} onChange={setStimulus} />
          <StimulusPreview stimulus={stimulus} accept={response.accept} />
        </Step>
        <NextArrow />

        <Step step={STEPS.response}>
          <Choice
            label={LABELS.accept}
            help={HELP_MESSAGES.accept}
            options={RESPONSE_OPTIONS.map((option) => ({ ...option, disabled: (option.value === "correct_lever" && !correctLeverApplies(stimulus)) || (option.value !== "correct_lever" && onlyCorrectLeverApplies(stimulus)) }))}
            value={response.accept}
            onChange={setAccept}
          />
          <HelpCheckbox
            label={LABELS.bias_correction}
            help={HELP_MESSAGES.bias_correction}
            checked={response.bias_correction.enabled}
            disabled={!biasCorrectionApplies(draft.stage)}
            onChange={setBiasCorrectionEnabled}
          />
          {response.bias_correction.enabled && (
            <SettingRow label={LABELS.max_presses}>
              <input
                type={"number"}
                min={1}
                style={{ width: "80px" }}
                value={Number.isNaN(response.bias_correction.max_presses) ? "" : response.bias_correction.max_presses}
                onChange={(event) => setMaxPresses(parseNumberInput(event.target.value))}
              />
            </SettingRow>
          )}
          {response.accept !== "none" && (
            <>
              <SettingRow label={LABELS.response_window_ms}>
                <DurationInput value={response.response_window_ms} unit={"ms"} unlimited onChange={(value) => setResponse({ response_window_ms: value })} />
              </SettingRow>
              <LightToggles label={LABELS.response_lights} help={HELP_MESSAGES.response_lights} outputs={response} onChange={setResponse} />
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
          <LightToggles label={LABELS.reward_lights} help={HELP_MESSAGES.reward_lights} outputs={reward} onChange={setReward} />
          {/* While disabled it shows unchecked, as the setting has no effect, and its saved value is kept */}
          <HelpCheckbox
            label={LABELS.keep_stimulus}
            help={HELP_MESSAGES.keep_stimulus}
            checked={keepStimulusApplies(draft.stage) && reward.keep_stimulus}
            disabled={!keepStimulusApplies(draft.stage)}
            onChange={(keep_stimulus) => setReward({ keep_stimulus })}
          />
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
