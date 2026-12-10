// React
import { ReactNode, useMemo, useRef } from "react";

// Blueprint components
import { Button, Card, Colors, Dialog, DialogBody, Icon, Intent, OverlayToaster } from "@blueprintjs/core";

// Charts
import { BarElement, CategoryScale, Chart as ChartJS, ChartDataset, ChartOptions, Legend, LinearScale, LineElement, Plugin, PointElement, Tooltip } from "chart.js";
import { Bar, Scatter } from "react-chartjs-2";

// Custom types
import { StatisticsDialogProps } from "../../../types";

// Measures
import { averageAccuracy, averageReactionTime, longestTrial, RasterRow, rasterRows, reactionTimes, runningAccuracy, TrialPoint, trainingTrials } from "../../lib/statistics";

ChartJS.register(BarElement, CategoryScale, Legend, LinearScale, LineElement, PointElement, Tooltip);

const OVERALL_COLOR = Colors.GRAY3;
const CUES = { left: { label: "Left Cue", color: Colors.BLUE3 }, right: { label: "Right Cue", color: Colors.ORANGE3 } };

// Rasters start this many seconds before stimulus onset
const RASTER_START_S = -0.5;

const PLOT_HEIGHT = "240px";

// Saved images have a white background instead of a transparent one
const whiteBackground: Plugin = {
  id: "whiteBackground",
  beforeDraw: (chart) => {
    const { ctx } = chart;
    ctx.save();
    ctx.globalCompositeOperation = "destination-over";
    ctx.fillStyle = Colors.WHITE;
    ctx.fillRect(0, 0, chart.width, chart.height);
    ctx.restore();
  },
};
const PLUGINS = [whiteBackground];

// Options shared by every plot
const baseOptions = (xTitle: string, yTitle: string, x: object, y: object) => ({
  animation: false as const,
  maintainAspectRatio: false,
  scales: {
    x: { title: { display: true, text: xTitle }, ...x },
    y: { title: { display: true, text: yTitle }, ...y },
  },
});

// ----- Trial plots -----

// A grey line through every trial, with a dot per trial colored by cue side
const trialData = (points: TrialPoint[]) => ({
  datasets: [
    {
      label: "Overall",
      data: points.map(({ trial, value }) => ({ x: trial, y: value })),
      showLine: true,
      borderColor: OVERALL_COLOR,
      backgroundColor: OVERALL_COLOR,
      pointRadius: 0,
      order: 1,
    },
    ...(["left", "right"] as const).map((side) => ({
      label: CUES[side].label,
      data: points.filter((point) => point.cueSide === side).map(({ trial, value }) => ({ x: trial, y: value })),
      borderColor: CUES[side].color,
      backgroundColor: CUES[side].color,
      pointRadius: 4,
      order: 0,
    })),
  ],
});

const trialOptions = (yTitle: string, yMax?: number): ChartOptions<"scatter"> =>
  baseOptions("Trial", yTitle, { min: 1, ticks: { precision: 0 } }, { min: 0, max: yMax });

// ----- Average plots -----

// `averages` are overall, left cue, and right cue
const averageData = (averages: (number | null)[]) => ({
  labels: ["Overall", CUES.left.label, CUES.right.label],
  datasets: [{ data: averages, backgroundColor: [OVERALL_COLOR, CUES.left.color, CUES.right.color] }],
});

const averageOptions = (yTitle: string, yMax?: number): ChartOptions<"bar"> => ({
  ...baseOptions("Cue", yTitle, {}, { min: 0, max: yMax }),
  plugins: { legend: { display: false } },
});

// Options that do not depend on the data
const ACCURACY_OPTIONS = trialOptions("Accuracy", 1);
const AVERAGE_ACCURACY_OPTIONS = averageOptions("Accuracy", 1);
const REACTION_TIME_OPTIONS = trialOptions("Reaction Time (s)");
const AVERAGE_REACTION_TIME_OPTIONS = averageOptions("Reaction Time (s)");

// ----- Raster plots -----

// One vertical tick per event, with trial 1 at the top
const rasterDataset = (label: string, rows: RasterRow[], color: string): ChartDataset<"scatter"> => ({
  label,
  data: rows.flatMap(({ trial, times }) => times.map((time) => ({ x: time, y: trial }))),
  pointStyle: "line",
  pointRotation: 90,
  pointRadius: 5,
  borderColor: color,
  backgroundColor: color,
  borderWidth: 2,
});

// Dashed line at stimulus onset
const onsetDataset = (trialCount: number): ChartDataset<"scatter"> => ({
  label: "Stimulus Onset",
  data: [{ x: 0, y: 0.5 }, { x: 0, y: trialCount + 0.5 }],
  showLine: true,
  borderColor: Colors.GRAY1,
  borderDash: [4, 4],
  borderWidth: 1,
  pointRadius: 0,
});

const rasterOptions = (trialCount: number, maxTime: number): ChartOptions<"scatter"> =>
  baseOptions(
    "Time from Stimulus Onset (s)",
    "Trial",
    { min: RASTER_START_S, max: Math.max(maxTime, 1) },
    { reverse: true, min: 0.5, max: Math.max(trialCount, 1) + 0.5, ticks: { precision: 0 } },
  );

// ----- Panels -----

type PlotPanelProps = {
  title: string;
  // Saved as `<subject>_<date>_<number>_<fileSuffix>.png`
  fileSuffix: string;
  sessionPath: string;
  canSave: boolean;
  onSaveError: (message: string) => void;
  children: ReactNode;
};

const PlotPanel = (props: PlotPanelProps) => {
  const plotRef = useRef<HTMLDivElement>(null);

  const savePlot = async () => {
    const image = plotRef.current?.querySelector("canvas")?.toDataURL("image/png");
    if (!image) return;
    // `Subjects/<subject>/<date>/<number>` names the file `<subject>_<date>_<number>`
    const sessionName = props.sessionPath.split("/").slice(1).join("_");
    const result = await window.dashboardAPI.plotSave(props.sessionPath, `${sessionName}_${props.fileSuffix}.png`, image);
    if (result.status === "error") props.onSaveError(result.message);
  };

  return (
    <Card style={{ display: "flex", flexDirection: "column", gap: "8px", padding: "8px" }}>
      <p style={{ marginBottom: "0px", fontWeight: "bold" }}>{props.title}</p>
      <div ref={plotRef} style={{ position: "relative", height: PLOT_HEIGHT }}>{props.children}</div>
      <div style={{ display: "flex", justifyContent: "flex-end" }}>
        <Button text={"Save Plot"} icon={"download"} size={"small"} disabled={!props.canSave} onClick={savePlot} />
      </div>
    </Card>
  );
};

const StatisticsDialog = (props: StatisticsDialogProps) => {
  // Recomputed when `props.records` changes
  const plots = useMemo(() => {
    const trials = trainingTrials(props.records);
    const trialCount = trials.length;
    const rasterEnd = longestTrial(trials);
    return {
      trialCount,
      accuracy: trialData(runningAccuracy(trials)),
      averageAccuracy: averageData(averageAccuracy(trials)),
      reactionTime: trialData(reactionTimes(trials)),
      averageReactionTime: averageData(averageReactionTime(trials)),
      lick: { datasets: [rasterDataset("Lick", rasterRows(trials, "nose_poke_on"), Colors.BLACK), onsetDataset(trialCount)] },
      lever: {
        datasets: [
          rasterDataset("Left Lever", rasterRows(trials, "left_lever_on"), CUES.left.color),
          rasterDataset("Right Lever", rasterRows(trials, "right_lever_on"), CUES.right.color),
          onsetDataset(trialCount),
        ],
      },
      rasterOptions: rasterOptions(trialCount, rasterEnd),
    };
  }, [props.records]);

  const statusColor = props.isSessionRunning ? Colors.GREEN3 : Colors.RED3;

  const toasterRef = useRef<OverlayToaster>(null);
  const panelProps = {
    sessionPath: props.sessionPath,
    canSave: !props.isSessionRunning,
    onSaveError: (message: string) => toasterRef.current?.show({ message: `Could not save plot: ${message}`, intent: Intent.DANGER, icon: "error", timeout: 6000 }),
  };

  return (
    <Dialog title={"Statistics"} icon={"timeline-line-chart"} isOpen onClose={props.onClose} style={{ width: "1100px" }}>
      <OverlayToaster ref={toasterRef} position={"bottom-right"} />
      <DialogBody style={{ display: "flex", flexDirection: "column", gap: "8px" }}>
        <div style={{ display: "flex", flexDirection: "row", gap: "16px", alignItems: "center", justifyContent: "space-between" }}>
          <p style={{ marginBottom: "0px", fontWeight: "bold" }}>Trials: {plots.trialCount}</p>
          <div style={{ display: "flex", flexDirection: "row", gap: "6px", alignItems: "center" }}>
            <Icon icon={"offline"} color={statusColor} className={props.isSessionRunning ? "status-pulse" : undefined} />
            <p style={{ marginBottom: "0px", fontWeight: "bold", color: statusColor }}>{props.isSessionRunning ? "Running" : "Stopped"}</p>
          </div>
        </div>
        <div style={{ display: "grid", gridTemplateColumns: "1fr 1fr", gap: "8px" }}>
          <PlotPanel title={"Accuracy by Trial"} fileSuffix={"accuracy"} {...panelProps}>
            <Scatter data={plots.accuracy} options={ACCURACY_OPTIONS} plugins={PLUGINS} />
          </PlotPanel>
          <PlotPanel title={"Averaged Accuracy"} fileSuffix={"accuracy_average"} {...panelProps}>
            <Bar data={plots.averageAccuracy} options={AVERAGE_ACCURACY_OPTIONS} plugins={PLUGINS} />
          </PlotPanel>
          <PlotPanel title={"Reaction Time by Trial"} fileSuffix={"reaction_time"} {...panelProps}>
            <Scatter data={plots.reactionTime} options={REACTION_TIME_OPTIONS} plugins={PLUGINS} />
          </PlotPanel>
          <PlotPanel title={"Averaged Reaction Time"} fileSuffix={"reaction_time_average"} {...panelProps}>
            <Bar data={plots.averageReactionTime} options={AVERAGE_REACTION_TIME_OPTIONS} plugins={PLUGINS} />
          </PlotPanel>
          <PlotPanel title={"Lick Events"} fileSuffix={"lick_raster"} {...panelProps}>
            <Scatter data={plots.lick} options={plots.rasterOptions} plugins={PLUGINS} />
          </PlotPanel>
          <PlotPanel title={"Lever Press Events"} fileSuffix={"lever_raster"} {...panelProps}>
            <Scatter data={plots.lever} options={plots.rasterOptions} plugins={PLUGINS} />
          </PlotPanel>
        </div>
      </DialogBody>
    </Dialog>
  );
};

export default StatisticsDialog;
