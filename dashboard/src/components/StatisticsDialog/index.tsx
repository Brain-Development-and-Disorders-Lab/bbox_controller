// React
import { ReactNode, useMemo, useRef, useState } from "react";

// Blueprint components
import { Button, Card, Colors, Dialog, DialogBody, Icon, OverlayToaster, SegmentedControl } from "@blueprintjs/core";

// Charts
import { BarElement, CategoryScale, Chart as ChartJS, ChartDataset, ChartOptions, ChartType, Legend, LinearScale, LineElement, Plugin, PointElement, Scale, Tooltip } from "chart.js";
import { Bar, Scatter } from "react-chartjs-2";

// Custom types
import { StatisticsDialogProps } from "../../../types";

// Measures
import {
  averageAccuracy,
  averageReactionTime,
  BySide,
  cumulativeRewards,
  intervalBands,
  longestTrial,
  Outcome,
  outcomeCounts,
  OUTCOMES,
  RasterBand,
  RasterRow,
  rasterRows,
  rasterTrials,
  reactionTimes,
  rewardCount,
  rewardRetrievalBands,
  rollingAccuracy,
  runningAccuracy,
  TimePoint,
  totalRewardValveTime,
  TrialPoint,
  trainingTrials,
  trialRate,
} from "../../lib/statistics";

// Utility functions
import { showToast } from "../../lib/util";

ChartJS.register(BarElement, CategoryScale, Legend, LinearScale, LineElement, PointElement, Tooltip);

const OVERALL_COLOR = Colors.GRAY3;
const SIDES = { left: { label: "Left Stimulus", color: Colors.BLUE3 }, right: { label: "Right Stimulus", color: Colors.ORANGE3 } };

// Rasters start this many seconds before stimulus onset
const RASTER_START_S = -0.5;

const PLOT_HEIGHT = "240px";

// Rolling accuracy is over this many of the latest trials
const ROLLING_WINDOW = 20;
const ROLLING_COLOR = Colors.VIOLET3;

const OUTCOME_STYLES: Record<Outcome, { label: string; color: string }> = {
  correct: { label: "Correct", color: Colors.GREEN3 },
  wrongChoice: { label: "Wrong Choice", color: Colors.RED3 },
  noResponse: { label: "No Response", color: Colors.GOLD3 },
  interrupted: { label: "Interrupted", color: Colors.GRAY3 },
};

// Trial rate is over this many of the latest minutes
const RATE_WINDOW_MIN = 5;
const RATE_COLOR = Colors.INDIGO3;
const REWARD_COLOR = Colors.TURQUOISE3;

// How many of the latest trials the rasters show
const RASTER_WINDOWS = ["5", "10", "20", "All"] as const;
type RasterWindow = (typeof RASTER_WINDOWS)[number];
const DEFAULT_RASTER_WINDOW: RasterWindow = "10";

// Backgrounds of the reward retrieval period and the inter-trial interval in the rasters
const REWARD_RETRIEVAL_COLOR = `${Colors.TURQUOISE4}40`;
const INTERVAL_COLOR = `${Colors.GRAY4}40`;

// Bands shaded in one color
type Shading = { color: string; bands: RasterBand[] };

declare module "chart.js" {
  // eslint-disable-next-line @typescript-eslint/no-unused-vars
  interface PluginOptionsByType<TType extends ChartType> {
    rasterShading?: { shadings: Shading[] };
  }
}

// Fills the chart canvas behind the plot with white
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

// Shades the raster rows' reward retrieval periods and intervals, behind the events
const rasterShading: Plugin<"scatter"> = {
  id: "rasterShading",
  beforeDatasetsDraw: (chart) => {
    // Chart.js types resolved options as partial. The shadings are set whole by `rasterOptions`.
    const shadings = (chart.options.plugins?.rasterShading?.shadings ?? []) as Shading[];
    const { ctx, chartArea, scales } = chart;
    ctx.save();
    ctx.beginPath();
    ctx.rect(chartArea.left, chartArea.top, chartArea.width, chartArea.height);
    ctx.clip();
    for (const { color, bands } of shadings) {
      ctx.fillStyle = color;
      for (const { trial, start, end } of bands) {
        const left = scales.x.getPixelForValue(start);
        const right = scales.x.getPixelForValue(end);
        const top = scales.y.getPixelForValue(trial - 0.5);
        const bottom = scales.y.getPixelForValue(trial + 0.5);
        ctx.fillRect(left, Math.min(top, bottom), right - left, Math.abs(bottom - top));
      }
    }
    ctx.restore();
  },
};

const PLUGINS = [whiteBackground];
const RASTER_PLUGINS = [whiteBackground, rasterShading];

// Options shared by every plot
const baseOptions = (xTitle: string, yTitle: string, x: object, y: object) => ({
  animation: false as const,
  maintainAspectRatio: false,
  scales: {
    x: { title: { display: true, text: xTitle }, ...x },
    y: { title: { display: true, text: yTitle }, ...y },
  },
});

// A trial axis has a tick at each whole trial only. Chart.js also adds ticks at the axis limits, such as 0.5.
const TRIAL_AXIS = {
  ticks: { precision: 0 },
  afterBuildTicks: (axis: Scale) => {
    axis.ticks = axis.ticks.filter((tick) => Number.isInteger(tick.value));
  },
};

// ----- Trial plots -----

// A grey line through every trial, with a dot per trial colored by stimulus side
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
      label: SIDES[side].label,
      data: points.filter((point) => point.stimSide === side).map(({ trial, value }) => ({ x: trial, y: value })),
      borderColor: SIDES[side].color,
      backgroundColor: SIDES[side].color,
      pointRadius: 4,
      order: 0,
    })),
  ],
});

// Half a trial of margin at each end of the trial axis
const trialOptions = (trialCount: number, yTitle: string, yMax?: number): ChartOptions<"scatter"> =>
  baseOptions("Trial", yTitle, { min: 0.5, max: Math.max(trialCount, 1) + 0.5, ...TRIAL_AXIS }, { min: 0, max: yMax });

// The rolling accuracy line, drawn over the cumulative one
const rollingDataset = (points: TrialPoint[]): ChartDataset<"scatter"> => ({
  label: `Last ${ROLLING_WINDOW} Trials`,
  data: points.map(({ trial, value }) => ({ x: trial, y: value })),
  showLine: true,
  borderColor: ROLLING_COLOR,
  backgroundColor: ROLLING_COLOR,
  pointRadius: 0,
  order: 2,
});

// ----- Average plots -----

const BAR_LABELS = ["Overall", SIDES.left.label, SIDES.right.label];

// One bar per side, in the order of `BAR_LABELS`
const bars = <Value,>({ overall, left, right }: BySide<Value>) => [overall, left, right];

const averageData = (averages: BySide<number | null>) => ({
  labels: BAR_LABELS,
  datasets: [{ data: bars(averages), backgroundColor: [OVERALL_COLOR, SIDES.left.color, SIDES.right.color] }],
});

const averageOptions = (yTitle: string, yMax?: number): ChartOptions<"bar"> => ({
  ...baseOptions("Stimulus Side", yTitle, {}, { min: 0, max: yMax }),
  plugins: { legend: { display: false } },
});

// Options that do not depend on the data
const AVERAGE_ACCURACY_OPTIONS = averageOptions("Accuracy", 1);
const AVERAGE_REACTION_TIME_OPTIONS = averageOptions("Reaction Time (s)");

// ----- Outcome plot -----

// One stacked bar each for every trial, left-stimulus trials, and right-stimulus trials
const outcomeData = (counts: Record<Outcome, BySide<number>>) => ({
  labels: BAR_LABELS,
  datasets: OUTCOMES.map((result) => ({ label: OUTCOME_STYLES[result].label, data: bars(counts[result]), backgroundColor: OUTCOME_STYLES[result].color })),
});

const OUTCOME_OPTIONS: ChartOptions<"bar"> = baseOptions("Stimulus Side", "Trials", { stacked: true }, { stacked: true, min: 0, ticks: { precision: 0 } });

// ----- Trial rate and rewards plot -----

const timeData = (rate: TimePoint[], rewards: TimePoint[]) => ({
  datasets: [
    {
      label: `Trials per Minute (last ${RATE_WINDOW_MIN} min)`,
      data: rate.map(({ minutes, value }) => ({ x: minutes, y: value })),
      showLine: true,
      borderColor: RATE_COLOR,
      backgroundColor: RATE_COLOR,
      pointRadius: 2,
      yAxisID: "y",
    },
    {
      label: "Rewards",
      data: rewards.map(({ minutes, value }) => ({ x: minutes, y: value })),
      showLine: true,
      stepped: true,
      borderColor: REWARD_COLOR,
      backgroundColor: REWARD_COLOR,
      pointRadius: 0,
      yAxisID: "y1",
    },
  ],
});

// Trial rate on the left axis, the running reward count on the right
const TIME_OPTIONS: ChartOptions<"scatter"> = {
  animation: false,
  maintainAspectRatio: false,
  scales: {
    x: { title: { display: true, text: "Session Time (min)" }, min: 0 },
    y: { title: { display: true, text: "Trials per Minute" }, min: 0 },
    y1: { title: { display: true, text: "Rewards" }, position: "right", min: 0, ticks: { precision: 0 }, grid: { drawOnChartArea: false } },
  },
};

// ----- Raster plots -----

// One vertical tick per event, with the earliest shown trial at the top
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

// Dashed line at stimulus onset, across the shown trials
const onsetDataset = (firstTrial: number, lastTrial: number): ChartDataset<"scatter"> => ({
  label: "Stimulus Onset",
  data: [{ x: 0, y: firstTrial - 0.5 }, { x: 0, y: lastTrial + 0.5 }],
  showLine: true,
  borderColor: Colors.GRAY1,
  borderDash: [4, 4],
  borderWidth: 1,
  pointRadius: 0,
});

// Legend entry for a shaded period. It has no points.
const shadingLegendDataset = (label: string, color: string): ChartDataset<"scatter"> => ({ label, data: [], borderColor: color, backgroundColor: color });

const rasterOptions = (firstTrial: number, lastTrial: number, maxTime: number, shadings: Shading[]): ChartOptions<"scatter"> => ({
  ...baseOptions(
    "Time from Stimulus Onset (s)",
    "Trial",
    { min: RASTER_START_S, max: Math.max(maxTime, 1) },
    { reverse: true, min: firstTrial - 0.5, max: Math.max(lastTrial, firstTrial) + 0.5, ...TRIAL_AXIS },
  ),
  plugins: { rasterShading: { shadings } },
});

// ----- Panels -----

type PlotPanelProps = {
  title: string;
  // Saved as `<subject>_<date>_<number>_<fileSuffix>.png`
  fileSuffix: string;
  sessionPath: string;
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
      <p style={{ fontWeight: "bold" }}>{props.title}</p>
      <div ref={plotRef} style={{ position: "relative", height: PLOT_HEIGHT }}>{props.children}</div>
      <div style={{ display: "flex", justifyContent: "flex-end" }}>
        <Button text={"Save Plot"} icon={"download"} size={"small"} onClick={savePlot} />
      </div>
    </Card>
  );
};

const StatisticsDialog = (props: StatisticsDialogProps) => {
  const [rasterWindow, setRasterWindow] = useState<RasterWindow>(DEFAULT_RASTER_WINDOW);

  // Recomputed when `props.records` changes
  const plots = useMemo(() => {
    const trials = trainingTrials(props.records);
    const trialCount = trials.length;
    return {
      trialCount,
      rewards: rewardCount(props.records),
      rewardValveTime: totalRewardValveTime(props.records),
      accuracy: { datasets: [...trialData(runningAccuracy(trials)).datasets, rollingDataset(rollingAccuracy(trials, ROLLING_WINDOW))] },
      accuracyOptions: trialOptions(trialCount, "Accuracy", 1),
      averageAccuracy: averageData(averageAccuracy(trials)),
      reactionTime: trialData(reactionTimes(trials)),
      reactionTimeOptions: trialOptions(trialCount, "Reaction Time (s)"),
      averageReactionTime: averageData(averageReactionTime(trials)),
      outcomes: outcomeData(outcomeCounts(trials)),
      time: timeData(trialRate(trials, RATE_WINDOW_MIN), cumulativeRewards(props.records)),
    };
  }, [props.records]);

  // Rasters show the latest trials only. Rows keep their trial numbers. Recomputed when `props.records` or the raster
  // window changes.
  const rasters = useMemo(() => {
    const allRaster = rasterTrials(props.records);
    const raster = rasterWindow === "All" ? allRaster : allRaster.slice(-Number(rasterWindow));
    const firstTrial = raster[0]?.number ?? 1;
    const lastTrial = allRaster.length;
    const shadings = [
      { label: "Reward Retrieval", color: REWARD_RETRIEVAL_COLOR, bands: rewardRetrievalBands(raster) },
      { label: "Inter-trial Interval", color: INTERVAL_COLOR, bands: intervalBands(raster) },
    ];
    // Each period's legend entry is only shown when the shown trials have that period
    const shadingLegend = shadings.filter((shading) => shading.bands.length > 0).map(({ label, color }) => shadingLegendDataset(label, color));
    const onset = onsetDataset(firstTrial, lastTrial);
    return {
      lick: { datasets: [rasterDataset("Lick", rasterRows(raster, "nose_poke_on"), Colors.BLACK), onset, ...shadingLegend] },
      lever: {
        datasets: [
          rasterDataset("Left Lever", rasterRows(raster, "left_lever_on"), SIDES.left.color),
          rasterDataset("Right Lever", rasterRows(raster, "right_lever_on"), SIDES.right.color),
          onset,
          ...shadingLegend,
        ],
      },
      options: rasterOptions(firstTrial, lastTrial, longestTrial(raster), shadings),
    };
  }, [props.records, rasterWindow]);

  const statusColor = props.isSessionRunning ? Colors.GREEN3 : Colors.RED3;

  const toasterRef = useRef<OverlayToaster>(null);
  const panelProps = {
    sessionPath: props.sessionPath,
    onSaveError: (message: string) => showToast(toasterRef.current, "danger", `Could not save plot: ${message}`),
  };

  return (
    <Dialog title={"Statistics"} icon={"timeline-line-chart"} isOpen onClose={props.onClose} style={{ width: "1100px" }}>
      <OverlayToaster ref={toasterRef} position={"bottom-right"} />
      <DialogBody style={{ display: "flex", flexDirection: "column", gap: "8px" }}>
        <div style={{ display: "flex", flexDirection: "row", gap: "16px", alignItems: "center", justifyContent: "space-between" }}>
          <p style={{ fontWeight: "bold" }}>
            Trials: {plots.trialCount} · Rewards: {plots.rewards} · Valve Time Requested: {plots.rewardValveTime.toFixed(2)} s
          </p>
          <div style={{ display: "flex", flexDirection: "row", gap: "8px", alignItems: "center", marginLeft: "auto" }}>
            <p>Event plots, latest trials:</p>
            <SegmentedControl
              size={"small"}
              options={RASTER_WINDOWS.map((value) => ({ label: value, value }))}
              value={rasterWindow}
              onValueChange={(value) => setRasterWindow(value as RasterWindow)}
            />
          </div>
          <div style={{ display: "flex", flexDirection: "row", gap: "6px", alignItems: "center" }}>
            <Icon icon={"offline"} color={statusColor} className={props.isSessionRunning ? "status-pulse" : undefined} />
            <p style={{ fontWeight: "bold", color: statusColor }}>{props.isSessionRunning ? "Running" : "Stopped"}</p>
          </div>
        </div>
        <div style={{ display: "grid", gridTemplateColumns: "1fr 1fr", gap: "8px" }}>
          <PlotPanel title={"Accuracy by Trial"} fileSuffix={"accuracy"} {...panelProps}>
            <Scatter data={plots.accuracy} options={plots.accuracyOptions} plugins={PLUGINS} />
          </PlotPanel>
          <PlotPanel title={"Averaged Accuracy"} fileSuffix={"accuracy_average"} {...panelProps}>
            <Bar data={plots.averageAccuracy} options={AVERAGE_ACCURACY_OPTIONS} plugins={PLUGINS} />
          </PlotPanel>
          <PlotPanel title={"Reaction Time by Trial"} fileSuffix={"reaction_time"} {...panelProps}>
            <Scatter data={plots.reactionTime} options={plots.reactionTimeOptions} plugins={PLUGINS} />
          </PlotPanel>
          <PlotPanel title={"Averaged Reaction Time"} fileSuffix={"reaction_time_average"} {...panelProps}>
            <Bar data={plots.averageReactionTime} options={AVERAGE_REACTION_TIME_OPTIONS} plugins={PLUGINS} />
          </PlotPanel>
          <PlotPanel title={"Trial Outcomes"} fileSuffix={"outcomes"} {...panelProps}>
            <Bar data={plots.outcomes} options={OUTCOME_OPTIONS} plugins={PLUGINS} />
          </PlotPanel>
          <PlotPanel title={"Trial Rate and Rewards"} fileSuffix={"trial_rate_rewards"} {...panelProps}>
            <Scatter data={plots.time} options={TIME_OPTIONS} plugins={PLUGINS} />
          </PlotPanel>
          <PlotPanel title={"Lick Events"} fileSuffix={"lick_raster"} {...panelProps}>
            <Scatter data={rasters.lick} options={rasters.options} plugins={RASTER_PLUGINS} />
          </PlotPanel>
          <PlotPanel title={"Lever Press Events"} fileSuffix={"lever_raster"} {...panelProps}>
            <Scatter data={rasters.lever} options={rasters.options} plugins={RASTER_PLUGINS} />
          </PlotPanel>
        </div>
      </DialogBody>
    </Dialog>
  );
};

export default StatisticsDialog;
