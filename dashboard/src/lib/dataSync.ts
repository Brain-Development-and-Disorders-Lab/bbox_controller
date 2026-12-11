// Data sync progress, grouped by session for the sync dialog

// Custom types
import type { DataFileStatus } from "../../types";

// Files outside a session folder, grouped together
export const OTHER_FILES = "Other files";

export type SessionProgress = {
  // `Subjects/<subject>/<date>/<number>`, or `OTHER_FILES`
  folder: string;
  // Files the device listed for this session
  total: number;
  // Files with a result, of any status
  received: number;
  written: number;
  // Files already in the data directory, which are not replaced
  skipped: number;
  // Paths of files that could not be written
  failed: string[];
};

// The session folder of a data file path, e.g. `Subjects/M001/2026-12-10/001` for
// `Subjects/M001/2026-12-10/001/alf/_ibl_trials.table.csv`
export const sessionFolder = (name: string): string => {
  const parts = name.split("/");
  return parts.length > 4 && parts[0] === "Subjects" ? parts.slice(0, 4).join("/") : OTHER_FILES;
};

// One entry per session in the order the device listed the files. Results for files that were not listed are ignored.
export const sessionProgress = (files: string[], results: Record<string, DataFileStatus>): SessionProgress[] => {
  const sessions = new Map<string, SessionProgress>();
  for (const name of files) {
    const folder = sessionFolder(name);
    const session = sessions.get(folder) ?? { folder, total: 0, received: 0, written: 0, skipped: 0, failed: [] };
    sessions.set(folder, session);
    session.total++;

    const status = results[name];
    if (status === undefined) continue;
    session.received++;
    if (status === "written") session.written++;
    if (status === "skipped") session.skipped++;
    if (status === "failed") session.failed.push(name);
  }
  return [...sessions.values()];
};
