// Blueprint components
import { Colors, Icon, Tag } from "@blueprintjs/core";

// Custom types
import { UpdateStatusProps } from "../../../types";

// Dashboard version
import { DASHBOARD_VERSION } from "../../lib/version";

// The dashboard's version, and a link to the newest release when one is available
const UpdateStatus = ({ updateVersion }: UpdateStatusProps) => {
  return (
    <div style={{ display: "flex", flexDirection: "row", gap: "8px", flexWrap: "wrap", alignItems: "center" }}>
      <p style={{ fontSize: "12px", color: Colors.GRAY1 }}>Behavior Box Dashboard v{DASHBOARD_VERSION}</p>
      {updateVersion && (
        <Tag intent={"warning"} icon={<Icon icon={"automatic-updates"} size={12} />} interactive title={"Open the release page"} onClick={() => window.dashboardAPI.releasePageOpen()}>
          Update Available: v{updateVersion}
        </Tag>
      )}
    </div>
  );
};

export default UpdateStatus;
