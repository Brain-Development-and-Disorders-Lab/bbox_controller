// Custom types
import { LabeledRowProps } from "../../../types";

const LabeledRow = (props: LabeledRowProps) => {
  return (
    <div style={{ display: "flex", flexDirection: "row", gap: "4px", flexWrap: "wrap", alignItems: "center", justifyContent: props.spread ? "space-between" : undefined, fontSize: props.fontSize }}>
      <p style={{ fontWeight: "bold" }}>{props.label}</p>
      {props.children}
    </div>
  );
};

export default LabeledRow;
