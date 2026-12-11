// Blueprint components
import { Checkbox } from "@blueprintjs/core";

// Custom types
import { DurationInputProps } from "../../../types";

// Utility functions
import { parseNumberInput } from "../../lib/util";

const DurationInput = (props: DurationInputProps) => {
  const isNoLimit = props.unlimited === true && props.value === 0;

  return (
    <div style={{ display: "flex", flexDirection: "row", gap: "4px", alignItems: "center" }}>
      {props.unlimited && (
        <Checkbox label={"Unlimited"} checked={isNoLimit} onChange={(event) => props.onChange(event.currentTarget.checked ? 0 : NaN)} />
      )}
      <input
        type={"number"}
        min={0}
        style={{ width: "80px" }}
        value={Number.isNaN(props.value) || isNoLimit ? "" : props.value}
        disabled={isNoLimit}
        onChange={(event) => props.onChange(parseNumberInput(event.target.value))}
      />
      <p style={{ width: "24px" }}>{props.unit}</p>
    </div>
  );
};

export default DurationInput;
