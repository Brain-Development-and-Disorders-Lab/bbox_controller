// The dashboard's version and commit. The dashboard and device are released together with the same version. The commit
// is not shown, it is recorded with each session.
import { version } from "../../package.json";

// Custom types
import { DeviceInfo } from "../../types";

export const DASHBOARD_VERSION = version;
export const DASHBOARD_COMMIT = __DASHBOARD_COMMIT__;

// Sessions run only when the device is the same version as the dashboard
export const isSameVersion = (info: DeviceInfo) => info.version === DASHBOARD_VERSION;

// Tooltip on *Start Session* and the *Version Mismatch* tag
export const versionMismatchMessage = (info: DeviceInfo) =>
  `Sessions cannot be started. Device version is v${info.version} and Dashboard version is v${DASHBOARD_VERSION}. Install the same version in order to run a session.`;

// Width at which the version mismatch tooltip wraps
export const VERSION_MISMATCH_TOOLTIP_WIDTH = "280px";
