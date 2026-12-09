// Blueprint types
import { IconName } from "@blueprintjs/core";

// Custom types
import { Device } from "../../types";

// Icon shown wherever a device is referenced
export const DEVICE_ICON: IconName = "desktop";

export const formatBytes = (bytes: number): string => {
  if (bytes < 0) return "Unknown";
  const units = ["B", "KB", "MB", "GB", "TB"];
  const exponent = Math.min(Math.floor(Math.log(Math.max(bytes, 1)) / Math.log(1024)), units.length - 1);
  return `${(bytes / 1024 ** exponent).toFixed(exponent === 0 ? 0 : 1)} ${units[exponent]}`;
};

export const isValidIPAddress = (address: string): boolean => {
  return address === "localhost" || /^(\d{1,3}\.){3}\d{1,3}$/.test(address);
};

// `localhost` and `127.0.0.1` reach the same device
export const isSameAddress = (a: Device["network"], b: Device["network"]): boolean => {
  const host = (ip: string) => ip === "localhost" ? "127.0.0.1" : ip;
  return host(a.ip) === host(b.ip) && a.port === b.port;
};

export const isValidPort = (port: number): boolean => {
  return Number.isInteger(port) && port >= 1 && port <= 65535;
};
