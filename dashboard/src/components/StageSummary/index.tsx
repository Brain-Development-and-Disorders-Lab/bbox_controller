// Blueprint components
import { Card } from "@blueprintjs/core";

// Custom components
import StimulusPreview from "../StimulusPreview";

// Custom types
import { StageSummaryProps } from "../../../types";

// Protocol format
import { stageSummary } from "../../lib/stageSummary";

const StageSummary = (props: StageSummaryProps) => {
  return (
    <div style={{ display: "flex", flexDirection: "column", gap: "8px" }}>
      <p style={{ fontWeight: "bold" }}>Trial</p>
      <StimulusPreview stimulus={props.stage.stimulus} accept={props.stage.response.accept} />
      <div style={{ display: "grid", gridTemplateColumns: "1fr 1fr", gap: "8px" }}>
        {stageSummary(props.stage, props.sessionDurationMin).map((section) => (
          <div key={section.title} style={{ display: "flex", flexDirection: "column", gap: "4px" }}>
            <p style={{ fontWeight: "bold" }}>{section.title}</p>
            <Card style={{ display: "flex", flexDirection: "column", gap: "4px", padding: "8px", height: "100%" }}>
              {section.rows.map(([label, value]) => (
                <div key={label} style={{ display: "flex", flexDirection: "row", gap: "8px", justifyContent: "space-between" }}>
                  <p>{label}</p>
                  <p style={{ fontWeight: "bold" }}>{value}</p>
                </div>
              ))}
            </Card>
          </div>
        ))}
      </div>
    </div>
  );
};

export default StageSummary;
