// Blueprint components
import { Button } from "@blueprintjs/core";

// Custom types
import { DialogActionsProps } from "../../../types";

const DialogActions = (props: DialogActionsProps) => {
  return (
    <div>
      <Button intent={"danger"} icon={"cross-circle"} text={"Cancel"} disabled={props.isBusy} onClick={props.onCancel} />
      <Button intent={"success"} icon={props.confirmIcon} text={props.confirmText} loading={props.isBusy} disabled={props.isConfirmDisabled} onClick={props.onConfirm} />
    </div>
  );
};

export default DialogActions;
