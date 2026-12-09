// Blueprint components
import { Card, Checkbox } from "@blueprintjs/core";

// Custom types
import { ProtocolParameterListProps, ProtocolParameters } from "../../../types";

// Protocol format
import { PROTOCOL_PARAMETERS, formatParameter, isNoLimit } from "../../lib/protocol";

const isNumber = (value: number | undefined): value is number => typeof value === "number" && !Number.isNaN(value);

type Key = keyof ProtocolParameters;

const ProtocolParameterList = (props: ProtocolParameterListProps) => {
  // An empty input is `undefined` with defaults, otherwise `NaN`, which validation reports on save
  const handleInputChange = (key: Key, text: string) => {
    props.onChange?.(key, text !== "" ? parseInt(text) : props.defaults ? undefined : NaN);
  };

  // Unchecked, the parameter uses its default if that has a limit, otherwise the input is left empty
  const handleNoLimitChange = (key: Key, checked: boolean) => {
    props.onChange?.(key, checked ? 0 : props.defaults && !isNoLimit(PROTOCOL_PARAMETERS[key], props.defaults[key]) ? undefined : NaN);
  };

  return (
    <Card style={{ padding: "8px", height: "100%" }}>
      <div style={{ display: "flex", flexDirection: "column", gap: "4px", width: "100%" }}>
        {(props.keys ?? (Object.keys(PROTOCOL_PARAMETERS) as Key[])).map((key) => {
          const info = PROTOCOL_PARAMETERS[key];
          const value = props.parameters[key] ?? props.defaults?.[key];
          const shown = (candidate: number | undefined) => isNumber(candidate) && !isNoLimit(info, candidate);
          return (
            <div key={key} style={{ display: "flex", flexDirection: "row", gap: "8px", flexWrap: "wrap", alignItems: "center", justifyContent: "space-between" }}>
              <p style={{ marginBottom: "0px" }}>{info.label}</p>
              {props.onChange ? (
                <div style={{ display: "flex", flexDirection: "row", gap: "4px", alignItems: "center" }}>
                  {info.unlimited && (
                    <Checkbox style={{ marginBottom: "0px" }} label={"No limit"} checked={isNoLimit(info, value)} onChange={(event) => handleNoLimitChange(key, event.currentTarget.checked)} />
                  )}
                  <input
                    type={"number"}
                    min={0}
                    style={{ width: "80px" }}
                    value={shown(props.parameters[key]) ? props.parameters[key] : ""}
                    placeholder={shown(props.defaults?.[key]) ? String(props.defaults?.[key]) : undefined}
                    disabled={isNoLimit(info, value)}
                    onChange={(event) => handleInputChange(key, event.target.value)}
                  />
                  <p style={{ marginBottom: "0px", width: "24px" }}>{info.unit}</p>
                </div>
              ) : (
                <p style={{ marginBottom: "0px", fontWeight: "bold" }}>{formatParameter(info, value)}</p>
              )}
            </div>
          );
        })}
      </div>
    </Card>
  );
};

export default ProtocolParameterList;
