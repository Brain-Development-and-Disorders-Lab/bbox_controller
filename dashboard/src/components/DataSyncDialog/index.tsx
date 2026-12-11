// React
import { useEffect, useMemo, useRef, useState } from "react";

// Blueprint components
import { Button, Callout, Card, Colors, Dialog, DialogBody, DialogFooter, Icon, ProgressBar } from "@blueprintjs/core";

// Custom components
import ErrorCallout from "../ErrorCallout";

// Custom types
import { DataFileStatus, DataSyncDialogProps, DataSyncProgress, DataSyncResult } from "../../../types";

// Session grouping
import { OTHER_FILES, SessionProgress, sessionProgress } from "../../lib/dataSync";

// `M001/2026-12-10/001` for a session folder
const sessionLabel = (folder: string) => folder === OTHER_FILES ? folder : folder.replace(/^Subjects\//, "");

// A session's status at the end of its row
const SessionStatus = ({ session, isDone }: { session: SessionProgress; isDone: boolean }) => {
  const isComplete = session.received === session.total && session.failed.length === 0;
  if (isComplete) {
    return (
      <div style={{ display: "flex", gap: "4px", alignItems: "center", color: Colors.GREEN3 }}>
        <Icon icon={"tick-circle"} size={12} />
        <span>{session.total} {session.total === 1 ? "file" : "files"}</span>
      </div>
    );
  }
  // Files that failed, or that the device listed but did not send
  if (isDone) {
    return (
      <div style={{ display: "flex", gap: "4px", alignItems: "center", color: Colors.RED3 }}>
        <Icon icon={"error"} size={12} />
        <span>{session.written} / {session.total} files</span>
      </div>
    );
  }
  if (session.received === 0) return <span style={{ color: Colors.GRAY3 }}>Waiting</span>;
  return <span>{session.received} / {session.total} files</span>;
};

// Starts a data sync from the device when opened and shows its progress by session, then a summary. Closing is
// possible only once the sync has finished.
const DataSyncDialog = ({ device, onClose }: DataSyncDialogProps) => {
  // Set when the device lists the files it will send
  const [started, setStarted] = useState<Extract<DataSyncProgress, { type: "started" }>>();
  // Result of each received file, keyed by path
  const [results, setResults] = useState<Record<string, DataFileStatus>>({});
  const [result, setResult] = useState<DataSyncResult>();
  const [openError, setOpenError] = useState<string>();

  // The progress listener is registered before the sync is requested. The ref keeps React's development double-run
  // of effects from requesting a second sync.
  const isRequested = useRef(false);
  useEffect(() => {
    const unsubscribe = window.dashboardAPI.onDeviceDataSyncProgress((progress) => {
      if (progress.id !== device.id) return;
      if (progress.type === "started") {
        setStarted(progress);
        setResults({});
      } else {
        setResults((current) => ({ ...current, [progress.name]: progress.status }));
      }
    });
    if (!isRequested.current) {
      isRequested.current = true;
      // A failed request ends the sync, so the dialog can be closed
      window.dashboardAPI.deviceDataSync(device)
        .then(setResult)
        .catch((error: Error) => setResult({ status: "error", message: error.message }));
    }
    return unsubscribe;
  }, [device.id]);

  const isDone = result !== undefined;
  const files = started?.files ?? [];
  const sessions = useMemo(() => sessionProgress(files, results), [files, results]);
  const receivedCount = sessions.reduce((sum, session) => sum + session.received, 0);
  const writtenCount = sessions.reduce((sum, session) => sum + session.written, 0);
  const skippedCount = sessions.reduce((sum, session) => sum + session.skipped, 0);
  const sessionsWritten = sessions.filter((session) => session.folder !== OTHER_FILES && session.written > 0).length;
  const directory = started?.directory ?? (result?.status === "synced" ? result.directory : undefined);

  // Unknown until the device lists its files. Full once the sync has finished.
  const progressValue = isDone || (started && files.length === 0) ? 1 : started ? receivedCount / files.length : undefined;

  // Files that failed to write, then files the device listed but did not send
  const problems = isDone && result.status === "synced"
    ? [
      ...sessions.flatMap((session) => session.failed.map((name) => `${name}: could not be written`)),
      ...files.filter((name) => results[name] === undefined).map((name) => `${name}: not received from the device`),
    ]
    : [];

  const openDataDirectory = async () => {
    const opened = await window.dashboardAPI.dataDirectoryOpen();
    setOpenError(opened.status === "error" ? opened.message : undefined);
  };

  return (
    <Dialog
      title={`Sync Data: ${device.name}`}
      icon={"refresh"}
      isOpen
      isCloseButtonShown={isDone}
      canEscapeKeyClose={isDone}
      canOutsideClickClose={false}
      onClose={() => isDone && onClose()}
      style={{ width: "640px" }}
    >
      <DialogBody style={{ display: "flex", flexDirection: "column", gap: "8px" }}>
        {/* Destination */}
        <div style={{ display: "flex", flexDirection: "row", gap: "8px", alignItems: "center", justifyContent: "space-between" }}>
          <p style={{ overflowWrap: "anywhere" }}>
            {directory ? <>Copying to <code>{directory}</code></> : "Waiting for the device to list its files..."}
          </p>
          <Button text={"Open Folder"} icon={"folder-open"} size={"small"} disabled={!directory} onClick={openDataDirectory} />
        </div>
        {openError && <p style={{ fontSize: "12px", color: Colors.RED3 }}>Could not open the folder: {openError}</p>}

        {/* Progress */}
        <ProgressBar
          value={progressValue}
          intent={result?.status === "error" || problems.length > 0 ? "danger" : isDone ? "success" : "primary"}
          animate={!isDone}
          stripes={!isDone}
        />
        {started && <p style={{ fontSize: "12px" }}>{receivedCount} / {files.length} files</p>}

        {/* Sessions in this sync */}
        {sessions.length > 0 && (
          <Card style={{ padding: "8px", maxHeight: "280px", overflowY: "auto", display: "flex", flexDirection: "column", gap: "4px", fontSize: "12px" }}>
            {sessions.map((session) => (
              <div key={session.folder} style={{ display: "flex", flexDirection: "row", gap: "8px", alignItems: "center", justifyContent: "space-between" }}>
                <code>{sessionLabel(session.folder)}</code>
                <SessionStatus session={session} isDone={isDone} />
              </div>
            ))}
          </Card>
        )}

        {started?.skippedSession && (
          <Callout intent={"warning"} icon={"warning-sign"}>
            <code>{sessionLabel(started.skippedSession)}</code> is still being recorded and was not copied. Sync again once the session ends.
          </Callout>
        )}

        {/* Summary */}
        {result?.status === "error" && <ErrorCallout title={"Sync failed"} errors={[result.message]} />}
        {result?.status === "synced" && (
          <Callout intent={problems.length > 0 ? "warning" : "success"} icon={problems.length > 0 ? "warning-sign" : "tick-circle"}>
            {files.length === 0
              ? "No new data to copy."
              : `Copied ${writtenCount} of ${files.length} files from ${sessionsWritten} ${sessionsWritten === 1 ? "session" : "sessions"}.`}
            {skippedCount > 0 && ` ${skippedCount} ${skippedCount === 1 ? "file was" : "files were"} already in the data directory and not replaced.`}
          </Callout>
        )}
        <ErrorCallout title={"Files not copied"} errors={problems} />
      </DialogBody>
      <DialogFooter actions={<Button text={"Close"} intent={"primary"} disabled={!isDone} onClick={onClose} />} />
    </Dialog>
  );
};

export default DataSyncDialog;
