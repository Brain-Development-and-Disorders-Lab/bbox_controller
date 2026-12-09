// Blueprint components
import { Card, Checkbox } from "@blueprintjs/core";

// Custom types
import { ProtocolParameterListProps } from "../../../types";

// Protocol format
import { formatParameter } from "../../lib/protocol";

const isNumber = (value: number | null | undefined): value is number => typeof value === "number" && !Number.isNaN(value);

const ProtocolParameterList = <K extends string>(props: ProtocolParameterListProps<K>) => {
  // An empty input is `undefined` with defaults, otherwise `NaN`, which validation reports on save
  const handleInputChange = (key: K, text: string) => {
    props.onChange?.(key, text !== "" ? parseInt(text) : props.defaults ? undefined : NaN);
  };

  // Unchecked, the parameter uses its default if that is a number, otherwise the input is left empty
  const handleNoLimitChange = (key: K, checked: boolean) => {
    props.onChange?.(key, checked ? null : props.defaults && props.defaults[key] !== null ? undefined : NaN);
  };

  return (
    <Card style={{ padding: "8px", height: "100%" }}>
      <div style={{ display: "flex", flexDirection: "column", gap: "4px", width: "100%" }}>
        {(props.keys ?? (Object.keys(props.info) as K[])).map((key) => {
          const info = props.info[key];
          const value = props.parameters[key] !== undefined ? props.parameters[key] : props.defaults?.[key];
          return (
            <div key={key} style={{ display: "flex", flexDirection: "row", gap: "8px", flexWrap: "wrap", alignItems: "center", justifyContent: "space-between" }}>
              <p style={{ marginBottom: "0px" }}>{info.label}</p>
              {props.onChange ? (
                <div style={{ display: "flex", flexDirection: "row", gap: "4px", alignItems: "center" }}>
                  {info.unlimited && (
                    <Checkbox style={{ marginBottom: "0px" }} label={"No limit"} checked={value === null} onChange={(event) => handleNoLimitChange(key, event.currentTarget.checked)} />
                  )}
                  <input
                    type={"number"}
                    min={0}
                    style={{ width: "80px" }}
                    value={isNumber(props.parameters[key]) ? props.parameters[key] : ""}
                    placeholder={isNumber(props.defaults?.[key]) ? String(props.defaults[key]) : undefined}
                    disabled={value === null}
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
