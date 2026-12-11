// Blueprint components
import { Colors, Icon, Tooltip } from "@blueprintjs/core";

// Custom types
import { InfoTipProps } from "../../../types";

// Longer messages wrap at this width instead of widening the tooltip
const MAX_WIDTH = "280px";

// An info icon that shows a help message on hover. Nothing is shown while the message is empty.
const InfoTip = (props: InfoTipProps) => {
  if (props.message.trim() === "") return null;

  return (
    <Tooltip content={<div style={{ maxWidth: MAX_WIDTH }}>{props.message}</div>} placement={"top"}>
      <Icon icon={"info-sign"} size={12} color={Colors.GRAY3} style={{ display: "flex", cursor: "help" }} />
    </Tooltip>
  );
};

export default InfoTip;
