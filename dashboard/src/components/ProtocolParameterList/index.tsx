// Blueprint components
import { Card, Colors } from "@blueprintjs/core";

// Custom types
import { ProtocolParameterListProps, ProtocolParameters } from "../../../types";

// Protocol format
import { PARAMETER_LABELS } from "../../lib/protocol";

// Protocol-wide or trial parameters, editable when `onChange` is given
const ProtocolParameterList = <K extends keyof ProtocolParameters = keyof ProtocolParameters>(props: ProtocolParameterListProps<K>) => {
  const inputValue = (key: K) => {
    const value = props.parameters[key];
    return value === undefined || Number.isNaN(value) ? "" : value;
  };

  // An empty input becomes `undefined` with defaults, otherwise `NaN`, which validation reports on save
  const handleChange = (key: K, text: string) => {
    props.onChange?.(key, text === "" && props.defaults ? undefined : parseInt(text));
  };

  return (
    <Card style={{ padding: "8px", height: "100%" }}>
      <div style={{ display: "flex", flexDirection: "column", gap: "4px", width: "100%" }}>
        {(props.keys ?? (Object.keys(PARAMETER_LABELS) as K[])).map((key) => (
          <div key={key} style={{ display: "flex", flexDirection: "column", gap: "2px" }}>
            <div style={{ display: "flex", flexDirection: "row", gap: "8px", flexWrap: "wrap", alignItems: "center", justifyContent: "space-between" }}>
              <p style={{ marginBottom: "0px" }}>{PARAMETER_LABELS[key]}</p>
              {props.onChange ? (
                <div style={{ display: "flex", flexDirection: "row", gap: "4px", flexWrap: "wrap", alignItems: "center" }}>
                  <input
                    type={"number"}
                    min={0}
                    style={{ width: "80px", outline: props.warnings?.[key] ? `1px solid ${Colors.ORANGE3}` : undefined }}
                    value={inputValue(key)}
                    placeholder={props.defaults && !Number.isNaN(props.defaults[key]) ? String(props.defaults[key]) : undefined}
                    disabled={props.disabled}
                    onChange={(event) => handleChange(key, event.target.value)}
                  />
                  <p style={{ marginBottom: "0px" }}>ms</p>
                </div>
              ) : (
                <p style={{ marginBottom: "0px", fontWeight: "bold" }}>{props.parameters[key]} ms</p>
              )}
            </div>
            {props.warnings?.[key] && <small style={{ color: Colors.ORANGE2, textAlign: "right" }}>{props.warnings[key]}</small>}
          </div>
        ))}
      </div>
    </Card>
  );
};

export default ProtocolParameterList;
