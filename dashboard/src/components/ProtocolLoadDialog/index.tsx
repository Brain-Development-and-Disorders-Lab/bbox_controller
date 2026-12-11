// Blueprint components
import { Colors, Dialog, DialogBody, DialogFooter } from "@blueprintjs/core";

// Custom components
import DialogActions from "../DialogActions";
import ErrorCallout from "../ErrorCallout";
import StageSummary from "../StageSummary";

// Custom types
import { ProtocolLoadDialogProps } from "../../../types";

// Protocol format
import { fileNameFromPath } from "../../lib/protocol";

const formatDate = (timestamp: string) => new Date(timestamp).toLocaleString();

// Read-only review of a protocol file, shown before it is loaded onto a device
const ProtocolLoadDialog = (props: ProtocolLoadDialogProps) => {
  const result = props.file?.result;
  const protocol = result?.success ? result.protocol : undefined;

  const handleConfirmClick = () => {
    if (props.file && protocol) {
      props.onConfirm({ filePath: props.file.filePath, protocol });
    }
  };

  return (
    <Dialog title={"Load Task Protocol"} icon={"import"} isOpen={props.isOpen} onClose={props.onClose} style={{ width: "680px" }}>
      <DialogBody style={{ display: "flex", flexDirection: "column", gap: "8px", padding: "8px" }}>
        <div style={{ display: "flex", flexDirection: "row", gap: "4px", alignItems: "end" }}>
          <p style={{ fontWeight: "bold" }}>File:</p>
          <p style={{ fontSize: "12px", fontFamily: "monospace" }} title={props.file?.filePath}>{props.file && fileNameFromPath(props.file.filePath)}</p>
        </div>

        {result && !result.success && (
          <div style={{ display: "flex", flexDirection: "column", gap: "8px" }}>
            <p>Select a different Protocol or resolve the following issues before continuing.</p>
            <ErrorCallout title={"Protocol file contains errors"} errors={result.errors} />
          </div>
        )}

        {protocol && (
          <>
            <div style={{ display: "flex", flexDirection: "column", gap: "4px" }}>
              <div style={{ display: "flex", flexDirection: "row", gap: "4px" }}>
                <p style={{ fontWeight: "bold" }}>Protocol Name:</p>
                <p>{protocol.metadata.name}</p>
              </div>
              {protocol.metadata.description !== "" && (
                <p style={{ color: Colors.GRAY1 }}>{protocol.metadata.description}</p>
              )}
              <p style={{ fontSize: "12px", color: Colors.GRAY2 }}>
                {protocol.metadata.author !== "" && `${protocol.metadata.author} · `}
                Created {formatDate(protocol.metadata.created_at)} · Modified {formatDate(protocol.metadata.modified_at)}
                {protocol.metadata.dashboard_version && ` · Dashboard v${protocol.metadata.dashboard_version}`}
              </p>
            </div>

            <StageSummary stage={protocol.stage} sessionDurationMin={protocol.session_duration_min} />
          </>
        )}
      </DialogBody>
      <DialogFooter
        actions={<DialogActions confirmText={"Confirm"} confirmIcon={"tick-circle"} isConfirmDisabled={!protocol} onCancel={props.onClose} onConfirm={handleConfirmClick} />}
      />
    </Dialog>
  );
};

export default ProtocolLoadDialog;
