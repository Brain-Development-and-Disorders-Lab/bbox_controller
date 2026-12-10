// React
import { useEffect, useMemo, useRef, useState } from "react";

// Blueprint components
import { Button, Card, Colors, Tag } from "@blueprintjs/core";

// Custom components
import DisplaySettingsDialog from "../DisplaySettingsDialog";
import StatusIndicator from "../StatusIndicator";
import ProtocolEditDialog from "../ProtocolEditDialog";
import ProtocolLoadDialog from "../ProtocolLoadDialog";
import StatisticsDialog from "../StatisticsDialog";

// Custom types
import {
  DeviceLog,
  DeviceSessionState,
  DeviceTabProps,
  DeviceTestState,
  InputChannel,
  LoadedProtocol,
  PendingProtocolFile,
  StatusIndicatorProps,
  TrialRecord,
} from "../../../types";

// Protocol format
import { fileNameFromPath, parseProtocol, timelineItemLabel } from "../../lib/protocol";

// Display settings
import { displaySettingsErrors } from "../../lib/display";

// Utility libraries
import consola from "consola";
import _ from "lodash";

// Valid commands
import { TEST_COMMANDS } from "../../../../shared/commands.json";

// Oldest console lines are dropped past this limit
const MAX_CONSOLE_LINES = 1000;

// Rows of the "Input Status" card, in display order
const INPUT_CHANNELS: { channel: InputChannel; label: string }[] = [
  { channel: "left_lever", label: "Left Lever" },
  { channel: "left_lever_light", label: "Left Lever Light" },
  { channel: "right_lever", label: "Right Lever" },
  { channel: "right_lever_light", label: "Right Lever Light" },
  { channel: "nose_poke", label: "Nose Poke" },
  { channel: "nose_light", label: "Nose Light" },
  { channel: "water_valve", label: "Water Valve" },
];

// Rows of the "Test Status" card. Output tests run for a duration, input tests wait for a trigger.
const TESTS: { command: string; label: string; hasDuration: boolean }[] = [
  { command: "test_water_delivery", label: "Test Water Delivery", hasDuration: true },
  { command: "test_input_levers", label: "Test Levers", hasDuration: false },
  { command: "test_led_levers", label: "Test Lever Lights", hasDuration: true },
  { command: "test_input_ir", label: "Test IR", hasDuration: false },
  { command: "test_led_port", label: "Test Nose Light", hasDuration: true },
  { command: "test_displays", label: "Test Displays", hasDuration: true },
];
const DEFAULT_TEST_DURATION_MS = 1000;

// How often the session and trial timers redraw while running
const TIMER_INTERVAL_MS = 250;

// Tests with no result use the indicator's default color
const testIndicatorStatus = (state?: DeviceTestState["state"]): StatusIndicatorProps["status"] => {
  if (state === "running") return "neutral";
  if (state === "passed") return "good";
  if (state === "failed") return "bad";
  return undefined;
};

// Local time as `HH:MM:SS.mmm`
const formatTime = (timestamp: number) => {
  const time = new Date(timestamp);
  const milliseconds = String(time.getMilliseconds()).padStart(3, "0");
  return `${time.toTimeString().slice(0, 8)}.${milliseconds}`;
};

// Console line text color by log level, readable on the black background. Other levels are white.
const LOG_LEVEL_COLORS: Partial<Record<DeviceLog["level"], string>> = {
  success: Colors.GREEN4,
  warning: Colors.ORANGE4,
  error: Colors.RED4,
  critical: Colors.RED4,
};

// A console line. `header` is shown in bold before `message`.
type ConsoleLine = { id: number; header: string; message: string; color: string };

const formatLog = (log: DeviceLog): Omit<ConsoleLine, "id"> => {
  // Pads the level to the longest name (`critical`) to align messages
  const level = `[${log.level}]`.padEnd(10);
  return { header: `${formatTime(log.timestamp)}\t${level}`, message: ` ${log.message}`, color: LOG_LEVEL_COLORS[log.level] ?? Colors.WHITE };
};

// Duration as `HH:MM:SS`
const formatDuration = (milliseconds: number) => {
  const seconds = Math.floor(milliseconds / 1000);
  return [Math.floor(seconds / 3600), Math.floor(seconds / 60) % 60, seconds % 60].map((part) => String(part).padStart(2, "0")).join(":");
};

// Console line marking a connection change
const formatEvent = (event: string): Omit<ConsoleLine, "id"> => ({ header: "", message: `----- ${event} at ${formatTime(Date.now())} -----`, color: Colors.WHITE });

const DeviceTab = (props: DeviceTabProps) => {
  const { device } = props;

  // ----- Display settings -----

  // Invalid settings disable *Start Session* and the display test. The dialog saves only valid settings.
  const { displaySettings } = device;
  const isDisplaySettingsValid = displaySettingsErrors(displaySettings).length === 0;
  const [isDisplaySettingsOpen, setIsDisplaySettingsOpen] = useState(false);

  // ----- Session -----

  const [subject, setSubject] = useState("");
  const [loadedProtocol, setLoadedProtocol] = useState<LoadedProtocol>();

  // Retained after the review closes. The dialog keeps its content during the close transition.
  const [pendingFile, setPendingFile] = useState<PendingProtocolFile>();
  const [isReviewOpen, setIsReviewOpen] = useState(false);

  // `isEditing` is retained after closing, as above
  const [protocolDialog, setProtocolDialog] = useState({ isOpen: false, isEditing: false });

  const handleProtocolOpenClick = async () => {
    const opened = await window.dashboardAPI.protocolOpen();
    if (opened.status === "canceled") return;

    const result = opened.status === "opened"
      ? parseProtocol(opened.contents)
      : { success: false as const, errors: [`Could not read file: ${opened.message}`] };
    setPendingFile({ filePath: opened.filePath, result });
    setIsReviewOpen(true);
  };

  const onProtocolConfirm = (loaded: LoadedProtocol) => {
    setLoadedProtocol(loaded);
    setIsReviewOpen(false);
  };

  // The device confirms with `session_state`, which enables stopping
  const startSession = () => {
    if (!loadedProtocol) return;
    window.dashboardAPI.deviceCommand(device, {
      command: "session_start",
      subject: subject.trim(),
      protocol: loadedProtocol.protocol,
      display_settings: displaySettings,
    });
  };

  const stopSession = () => window.dashboardAPI.deviceCommand(device, { command: "session_stop" });

  // ----- Live device state -----

  const [inputState, setInputState] = useState<Partial<Record<InputChannel, boolean>>>({});
  const [testStates, setTestStates] = useState<Record<string, DeviceTestState["state"]>>({});
  const [sessionState, setSessionState] = useState<DeviceSessionState>();
  // A disconnected device is treated as not running
  const isSessionRunning = device.status === "connected" && sessionState?.state === "running";

  // Trial records of the current session keyed by `trialNum`. Cleared when a different, non-empty `session_path` is reported.
  const [sessionTrials, setSessionTrials] = useState<{ sessionPath: string; records: Record<number, TrialRecord> }>({ sessionPath: "", records: {} });
  const [isStatisticsOpen, setIsStatisticsOpen] = useState(false);

  useEffect(() => {
    const unsubscribeInput = window.dashboardAPI.onDeviceInputState((update) => {
      if (update.id === device.id) setInputState(update.state);
    });
    const unsubscribeTest = window.dashboardAPI.onDeviceTestState((update) => {
      if (update.id === device.id) setTestStates((current) => ({ ...current, [update.test]: update.state }));
    });
    const unsubscribeSession = window.dashboardAPI.onDeviceSessionState((update) => {
      if (update.id !== device.id) return;
      setSessionState(update);
      // An empty `session_path` leaves the stored trials unchanged
      if (update.session_path !== "") {
        setSessionTrials((current) => current.sessionPath === update.session_path ? current : { sessionPath: update.session_path, records: {} });
      }
    });
    // The device sends `session_state` before its trial records, including replayed records
    const unsubscribeTrial = window.dashboardAPI.onDeviceTrialRecord(({ id, trial, states, events }) => {
      if (id === device.id) setSessionTrials((current) => ({ ...current, records: { ...current.records, [trial.trialNum]: { trial, states, events } } }));
    });
    return () => {
      unsubscribeInput();
      unsubscribeTest();
      unsubscribeSession();
      unsubscribeTrial();
    };
  }, [device.id]);

  // Timers add the time since the last update to the device's elapsed times
  const [now, setNow] = useState(Date.now());
  useEffect(() => {
    if (!isSessionRunning) return;
    const interval = setInterval(() => setNow(Date.now()), TIMER_INTERVAL_MS);
    return () => clearInterval(interval);
  }, [isSessionRunning]);

  const sinceUpdate = sessionState && isSessionRunning ? Math.max(0, now - sessionState.received_at) : 0;
  const sessionElapsed = sessionState ? sessionState.session_elapsed_ms + sinceUpdate : 0;
  const trialElapsed = sessionState?.trial ? sessionState.trial.elapsed_ms + sinceUpdate : 0;

  // Named from the loaded timeline, falling back to the ID the device reported
  const activeTrial = sessionState?.trial;
  const activeTrialItem = activeTrial ? loadedProtocol?.protocol.timeline.items.find((item) => item.id === activeTrial.item_id) : undefined;
  const activeTrialLabel = activeTrial ? (activeTrialItem ? timelineItemLabel(activeTrialItem) : activeTrial.item_id) : "None";

  // Folder on the device holding the session's data, relative to its data root
  const sessionPath = sessionState?.session_path || "None";

  const sessionRecords = useMemo(() => Object.values(sessionTrials.records), [sessionTrials.records]);

  // Output test durations, keyed by command
  const [testDurations, setTestDurations] = useState<Record<string, number>>({});
  const testDuration = (command: string) => testDurations[command] ?? DEFAULT_TEST_DURATION_MS;

  const sendTestCommand = (command: string, parameter: number) => {
    if (TEST_COMMANDS.includes(command)) {
      const display = command === "test_displays" ? { display_settings: displaySettings } : {};
      window.dashboardAPI.deviceCommand(device, { command, parameter, ...display });
    } else {
      consola.error("Unknown test command:", command);
    }
  };

  // ----- Console -----

  const [consoleLines, setConsoleLines] = useState<ConsoleLine[]>([]);
  const consoleRef = useRef<HTMLDivElement>(null);
  const consoleAtBottom = useRef(true);
  // Next unique `ConsoleLine` ID
  const nextConsoleLineId = useRef(0);
  const appendConsoleLine = (line: Omit<ConsoleLine, "id">) => {
    const id = nextConsoleLineId.current++;
    setConsoleLines((current) => [...current, { id, ...line }].slice(-MAX_CONSOLE_LINES));
  };

  useEffect(() => {
    return window.dashboardAPI.onDeviceLog((log) => {
      if (log.id === device.id) appendConsoleLine(formatLog(log));
    });
  }, [device.id]);

  // Scrolls the console to the newest line unless the user has scrolled up
  useEffect(() => {
    if (consoleRef.current && consoleAtBottom.current) {
      consoleRef.current.scrollTop = consoleRef.current.scrollHeight;
    }
  }, [consoleLines]);

  const onConsoleScroll = () => {
    const element = consoleRef.current;
    if (element) {
      consoleAtBottom.current = element.scrollHeight - element.scrollTop - element.clientHeight < 16;
    }
  };

  // Clears state on a new connection and marks connection changes in the console
  const previousStatus = useRef(device.status);
  useEffect(() => {
    const previous = previousStatus.current;
    previousStatus.current = device.status;
    if (device.status === previous) return;

    if (device.status === "connecting") {
      setConsoleLines([]);
      setInputState({});
      setTestStates({});
      setSessionState(undefined);
    } else if (device.status === "connected") {
      appendConsoleLine(formatEvent("Connected"));
    } else if (device.status === "disconnected") {
      appendConsoleLine(formatEvent(previous === "connecting" ? "Connection failed" : "Disconnected"));
    }
  }, [device.status]);

  return (
    <div style={{ display: "flex", flexDirection: "column", gap: "8px", flex: 1, minHeight: 0 }}>
      <p style={{ marginBottom: "0px" }}>Session Management</p>
      <Card style={{ display: "flex", flexDirection: "column", gap:"8px", padding: "8px" }}>
        <div style={{ display: "flex", flexDirection: "row", gap: "8px", flexWrap: "wrap", alignItems: "center" }}>
          <p style={{ marginBottom: "0px" }}>Subject:</p>
          <input type={"text"} placeholder={"Enter subject"} style={{ minWidth: "320px" }} value={subject} disabled={isSessionRunning} onChange={(event) => setSubject(event.target.value)} />
        </div>
        <div style={{ display: "flex", flexDirection: "row", gap: "8px", flexWrap: "wrap", alignItems: "center" }}>
          <p style={{ marginBottom: "0px" }}>Protocol:</p>
          {loadedProtocol ? (
            <Tag icon={"document"} size={"large"} minimal onRemove={isSessionRunning ? undefined : () => setLoadedProtocol(undefined)} title={loadedProtocol.filePath}>
              {fileNameFromPath(loadedProtocol.filePath)}
            </Tag>
          ) : (
            <Button text={"Choose a protocol file..."} icon={"folder-open"} alignText={"start"} style={{ minWidth: "320px" }} onClick={handleProtocolOpenClick} />
          )}
        </div>
        <div style={{ display: "flex", flexDirection: "row", gap: "8px" }}>
          <Button text={"New Protocol"} icon={"add"} size={"small"} disabled={!_.isUndefined(loadedProtocol)} onClick={() => setProtocolDialog({ isOpen: true, isEditing: false })} />
          <Button text={"Edit Protocol"} icon={"edit"} size={"small"} disabled={_.isUndefined(loadedProtocol) || isSessionRunning} onClick={() => setProtocolDialog({ isOpen: true, isEditing: true })} />
          <Button text={"Display Settings"} icon={"presentation"} size={"small"} onClick={() => setIsDisplaySettingsOpen(true)} />
          <Button text={"Start Session"} icon={"play"} intent={"success"} size={"small"} disabled={device.status !== "connected" || _.isUndefined(loadedProtocol) || subject.trim() === "" || !isDisplaySettingsValid || isSessionRunning} onClick={startSession} />
          <Button text={"Stop Session"} icon={"stop"} intent={"danger"} size={"small"} disabled={device.status !== "connected" || !isSessionRunning} onClick={stopSession} />
        </div>
        {!isDisplaySettingsValid && <p style={{ marginBottom: "0px", fontSize: "12px", color: "red" }}>The display settings are invalid. Open <b>Display Settings</b> to correct them.</p>}
      </Card>

      {/* Status Group */}
      <div style={{ display: "flex", flexDirection: "row", gap: "8px" }}>
        {/* Input Status */}
        <div style={{ display: "flex", flexDirection: "column", gap: "8px", width: "20%" }}>
          <p style={{ marginBottom: "0px" }}>Input Status</p>
          <Card style={{ display: "flex", flexDirection: "column", gap:"8px", padding: "8px" }}>
            {INPUT_CHANNELS.map(({ channel, label }) => (
              <div key={channel} style={{ display: "flex", flexDirection: "row", gap: "8px", flexWrap: "wrap", alignItems: "center", justifyContent: "space-between" }}>
                <p style={{ marginBottom: "0px" }}>{label}</p>
                <StatusIndicator status={inputState[channel] ? "good" : "bad"} />
              </div>
            ))}
          </Card>
        </div>

        {/* Test Status */}
        <div style={{ display: "flex", flexDirection: "column", gap: "8px", width: "40%" }}>
          <p style={{ marginBottom: "0px" }}>Test Status</p>
          <Card style={{ display: "flex", flexDirection: "column", gap:"8px", padding: "8px" }}>
            {TESTS.map(({ command, label, hasDuration }) => (
              <div key={command} style={{ display: "flex", flexDirection: "row", gap: "8px", flexWrap: "wrap", alignItems: "center", justifyContent: "space-between" }}>
                <p style={{ marginBottom: "0px" }}>{label}</p>
                <div style={{ display: "flex", flexDirection: "row", gap: "4px", flexWrap: "wrap", alignItems: "center" }}>
                  {hasDuration && (
                    <>
                      <input type={"number"} style={{ width: "60px" }} value={Number.isNaN(testDuration(command)) ? "" : testDuration(command)} onChange={(event) => setTestDurations((current) => ({ ...current, [command]: parseInt(event.target.value) }))} />
                      <p style={{ marginBottom: "0px" }}>ms</p>
                      <div style={{ width: "2px" }} />
                    </>
                  )}
                  <StatusIndicator status={testIndicatorStatus(testStates[command])} />
                  <div style={{ width: "2px" }} />
                  <Button text={"Test"} size={"small"} disabled={device.status !== "connected" || testStates[command] === "running" || (command === "test_displays" && !isDisplaySettingsValid)} onClick={() => sendTestCommand(command, hasDuration ? testDuration(command) : 0)} />
                </div>
              </div>
            ))}
          </Card>
        </div>

        {/* Session Statistics */}
        <div style={{ display: "flex", flexDirection: "column", gap: "8px", width: "40%" }}>
          <p style={{ marginBottom: "0px" }}>Session Statistics</p>
          <Card style={{ display: "flex", flexDirection: "column", gap:"8px", padding: "8px" }}>
            <div style={{ display: "flex", flexDirection: "row", gap: "8px", flexWrap: "wrap", alignItems: "center", justifyContent: "space-between" }}>
              <p style={{ marginBottom: "0px", fontWeight: "bold" }}>Trials</p>
              <p style={{ marginBottom: "0px", fontWeight: "bold" }}>{sessionState?.statistics.n_trials ?? 0}</p>
            </div>
            <div style={{ display: "flex", flexDirection: "row", gap: "8px", flexWrap: "wrap", alignItems: "center", justifyContent: "space-between" }}>
              <p style={{ marginBottom: "0px", fontWeight: "bold" }}>Trial Time</p>
              <p style={{ marginBottom: "0px", fontWeight: "bold", color: Colors.BLUE3 }}>{formatDuration(trialElapsed)}</p>
            </div>
            <div style={{ display: "flex", flexDirection: "row", gap: "8px", flexWrap: "wrap", alignItems: "center", justifyContent: "space-between" }}>
              <p style={{ marginBottom: "0px", fontWeight: "bold" }}>Active Trial</p>
              <p style={{ marginBottom: "0px", fontWeight: "bold" }}>{activeTrialLabel}</p>
            </div>
            <div style={{ display: "flex", flexDirection: "row", gap: "8px", flexWrap: "wrap", alignItems: "center", justifyContent: "space-between" }}>
              <p style={{ marginBottom: "0px", fontWeight: "bold" }}>Session Time</p>
              <p style={{ marginBottom: "0px", fontWeight: "bold", color: Colors.BLUE3 }}>{formatDuration(sessionElapsed)}</p>
            </div>
            <div style={{ display: "flex", flexDirection: "row", gap: "8px", flexWrap: "wrap", alignItems: "center", justifyContent: "space-between" }}>
              <p style={{ marginBottom: "0px", fontWeight: "bold" }}>Session</p>
              <p style={{ marginBottom: "0px", fontWeight: "bold" }}>{sessionPath}</p>
            </div>
          </Card>
          <Button text={"Statistics"} icon={"timeline-line-chart"} intent={"primary"} disabled={sessionTrials.sessionPath === ""} onClick={() => setIsStatisticsOpen(true)} />
        </div>
      </div>

      {/* Console */}
      <div style={{ display: "flex", flexDirection: "column", gap: "8px", width: "100%", flex: 1, minHeight: 0 }}>
        <p style={{ marginBottom: "0px" }}>Console</p>
        <div ref={consoleRef} onScroll={onConsoleScroll} style={{ backgroundColor: "black", color: Colors.WHITE, fontFamily: "monospace", fontSize: "10px", flex: 1, minHeight: "240px", width: "100%", padding: "6px 10px", borderRadius: "2px", overflowY: "auto", whiteSpace: "pre-wrap", overflowWrap: "anywhere" }}>
          {consoleLines.length === 0 && <span style={{ color: Colors.GRAY3 }}>Connect to the device to view logs</span>}
          {consoleLines.map(({ id, header, message, color }) => (
            <div key={id} style={{ color }}>
              <b>{header}</b>
              {message}
            </div>
          ))}
        </div>
      </div>

      <ProtocolEditDialog
        isOpen={protocolDialog.isOpen}
        loaded={protocolDialog.isEditing ? loadedProtocol : undefined}
        onClose={() => setProtocolDialog((current) => ({ ...current, isOpen: false }))}
        onSave={setLoadedProtocol}
      />
      <DisplaySettingsDialog
        isOpen={isDisplaySettingsOpen}
        settings={displaySettings}
        isLocked={isSessionRunning}
        onClose={() => setIsDisplaySettingsOpen(false)}
        onSave={props.onDisplaySettingsSave}
      />
      {isStatisticsOpen && (
        <StatisticsDialog records={sessionRecords} sessionPath={sessionTrials.sessionPath} isSessionRunning={isSessionRunning} onClose={() => setIsStatisticsOpen(false)} />
      )}
      <ProtocolLoadDialog isOpen={isReviewOpen} file={pendingFile} onClose={() => setIsReviewOpen(false)} onConfirm={onProtocolConfirm} />
    </div>
  );
};

export default DeviceTab;
