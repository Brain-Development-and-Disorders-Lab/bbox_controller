// Blueprint types
import { IconName, OverlayToaster } from "@blueprintjs/core";

// Custom types
import { Device } from "../../types";

// Icon shown wherever a device is referenced
export const DEVICE_ICON: IconName = "desktop";

// Each toast intent has one icon
const TOAST_ICONS: Record<"success" | "warning" | "danger", IconName> = {
  success: "tick-circle",
  warning: "warning-sign",
  danger: "error",
};

export const showToast = (toaster: OverlayToaster | null, intent: keyof typeof TOAST_ICONS, message: string, timeout = 6000) => {
  toaster?.show({ message, intent, icon: TOAST_ICONS[intent], timeout });
};

export const formatBytes = (bytes: number): string => {
  if (bytes < 0) return "Unknown";
  const units = ["B", "KB", "MB", "GB", "TB"];
  const exponent = Math.min(Math.floor(Math.log(Math.max(bytes, 1)) / Math.log(1024)), units.length - 1);
  return `${(bytes / 1024 ** exponent).toFixed(exponent === 0 ? 0 : 1)} ${units[exponent]}`;
};

// A hostname such as `bbox-1.local` or `localhost`, or an IPv4 address: dot-separated labels of letters, digits, and
// hyphens, each 1 to 63 characters and not starting or ending with a hyphen
const HOST_LABEL = "[a-zA-Z0-9]([a-zA-Z0-9-]{0,61}[a-zA-Z0-9])?";
const HOST_PATTERN = new RegExp(`^(?=.{1,253}$)${HOST_LABEL}(\\.${HOST_LABEL})*$`);

export const isValidHost = (host: string): boolean => HOST_PATTERN.test(host);

// Hostnames are compared ignoring case. `localhost` and `127.0.0.1` reach the same device.
export const isSameAddress = (a: Device["network"], b: Device["network"]): boolean => {
  const normalize = (host: string) => host.toLowerCase() === "localhost" ? "127.0.0.1" : host.toLowerCase();
  return normalize(a.host) === normalize(b.host) && a.port === b.port;
};

// A number input's value, `NaN` when empty. Fractions are kept and reported by validation.
export const parseNumberInput = (value: string): number => value.trim() === "" ? NaN : Number(value);

export const isValidPort = (port: number): boolean => {
  return Number.isInteger(port) && port >= 1 && port <= 65535;
};
