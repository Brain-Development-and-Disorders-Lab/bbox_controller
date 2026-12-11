// Blueprint components
import { Colors } from "@blueprintjs/core";

// Custom types
import { StimulusPreviewProps } from "../../../types";

// Protocol format
import { DisplayPattern, StimulusTrial, possibleStimulusTrials } from "../../lib/protocol";

// Utility libraries
import _ from "lodash";

// Bars drawn as stripes, a blank display as a plain box
const PATTERN_BACKGROUNDS: Record<DisplayPattern, string> = {
  vertical: `repeating-linear-gradient(90deg, ${Colors.DARK_GRAY3} 0 3px, ${Colors.LIGHT_GRAY3} 3px 6px)`,
  horizontal: `repeating-linear-gradient(0deg, ${Colors.DARK_GRAY3} 0 3px, ${Colors.LIGHT_GRAY3} 3px 6px)`,
  blank: Colors.LIGHT_GRAY4,
};

const PATTERN_NAMES: Record<DisplayPattern, string> = { vertical: "Vertical bars", horizontal: "Horizontal bars", blank: "Blank" };

const SMALL_TEXT = { fontSize: "12px", lineHeight: "16px" };

const Display = (props: { side: string; pattern: DisplayPattern }) => (
  <div style={{ display: "flex", flexDirection: "column", alignItems: "center", gap: "2px" }}>
    <div title={`${props.side} display: ${PATTERN_NAMES[props.pattern]}`} style={{ width: "48px", height: "30px", borderRadius: "2px", border: `1px solid ${Colors.GRAY3}`, background: PATTERN_BACKGROUNDS[props.pattern] }} />
    <span className={"bp6-text-muted"} style={SMALL_TEXT}>{props.side[0]}</span>
  </div>
);

const StimulusPreview = (props: StimulusPreviewProps) => {
  const trials = possibleStimulusTrials(props.stimulus);

  // The response rewarded in a trial
  const outcome = (trial?: StimulusTrial): string => {
    if (props.accept === "none") return "Reward at onset";
    if (props.accept === "any_lever" || !trial) return "Either lever correct";
    return `${_.capitalize(trial.side)} lever correct`;
  };

  const card = (key: string, left: DisplayPattern, right: DisplayPattern, trial?: StimulusTrial) => (
    <div key={key} style={{ display: "flex", flexDirection: "column", alignItems: "center", gap: "2px", padding: "6px 4px", textAlign: "center", borderRadius: "4px", backgroundColor: Colors.LIGHT_GRAY5, border: `1px solid ${Colors.LIGHT_GRAY2}` }}>
      <div style={{ display: "flex", flexDirection: "row", gap: "6px" }}>
        <Display side={"Left"} pattern={left} />
        <Display side={"Right"} pattern={right} />
      </div>
      <span style={{ ...SMALL_TEXT, fontWeight: "bold" }}>{outcome(trial)}</span>
    </div>
  );

  return (
    <div style={{ display: "grid", gridTemplateColumns: "repeat(4, 1fr)", gap: "6px" }}>
      {trials.length === 0 ? card("none", "blank", "blank") : trials.map((trial) => card(trial.side, trial.left, trial.right, trial))}
    </div>
  );
};

export default StimulusPreview;
