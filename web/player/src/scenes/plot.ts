// A line chart that grows as the algorithm runs.

import * as THREE from 'three';
import { Line2 } from 'three/addons/lines/Line2.js';
import { LineGeometry } from 'three/addons/lines/LineGeometry.js';
import { LineMaterial } from 'three/addons/lines/LineMaterial.js';
import type { CSS2DObject } from 'three/addons/renderers/CSS2DRenderer.js';

import { spaced } from '../layers';
import type { PlotState, Structure } from '../model';
import { formatNumber } from '../plane';
import { damp, type SceneView } from '../stage';
import type { Theme } from '../theme';
import { label, removeLabel, setText } from './labels';

const WIDTH = 7;
const HEIGHT = 4.2;
const LINE = 0.07;
/** World units between the baselines of two names beside the chart. */
const NAME_GAP = 0.48;
/**
 * Pixels between the baselines of two names, at least: the names are never set smaller than 9
 * pixels, so on a small chart they need more than NAME_GAP world units to stay apart.
 */
const NAME_GAP_PIXELS = 12;
/** Roughly how wide one character of the chart's small text is, in world units. */
const TICK_CHAR = 0.17;
const NAME_CHAR = 0.22;

interface SeriesVisual {
  line: Line2;
  head: THREE.Mesh<THREE.SphereGeometry, THREE.MeshBasicMaterial>;
  name: CSS2DObject;
  /** A thin line from the end of the series to its name, when the name had to move away. */
  leader: THREE.Line<THREE.BufferGeometry, THREE.LineBasicMaterial>;
  count: number;
  /** Where the newest point is, and where the marker is on its way there. */
  target: THREE.Vector3;
}

interface ReferenceVisual {
  line: THREE.Line<THREE.BufferGeometry, THREE.LineDashedMaterial>;
  name: CSS2DObject;
  leader: THREE.Line<THREE.BufferGeometry, THREE.LineBasicMaterial>;
  /** Height in the chart, or null while the line is not drawn. */
  y: number | null;
}

/** A name to place beside the chart: it wants to sit at `y` and must keep clear of the others. */
interface Placed {
  name: CSS2DObject;
  leader: THREE.Line<THREE.BufferGeometry, THREE.LineBasicMaterial>;
  x: number;
  y: number;
}

/**
 * Heights for names that want to sit at `wanted`, at least `gap` apart and within `low`..`high`
 * where there is room, each as near its wish as it can be. The order of the names is kept.
 */
export function spreadLabels(wanted: number[], gap: number, low: number, high: number): number[] {
  if (wanted.length === 0) return [];
  const order = wanted.map((_, k) => k).sort((a, b) => wanted[a] - wanted[b] || a - b);
  const placed = spaced(order.map((k) => wanted[k] / gap)).map((y) => y * gap);
  // Keep the column inside the chart's height, or centre it on the chart if it is taller.
  const span = placed[placed.length - 1] - placed[0];
  let shift = 0;
  if (span > high - low) shift = (low + high) / 2 - (placed[0] + span / 2);
  else if (placed[0] < low) shift = low - placed[0];
  else if (placed[placed.length - 1] > high) shift = high - placed[placed.length - 1];
  const out = new Array<number>(wanted.length);
  order.forEach((k, rank) => (out[k] = placed[rank] + shift));
  return out;
}

/** The decades from `low` to `high` (both powers of ten), at most `most` of them, evenly chosen. */
export function decades(low: number, high: number, most = 6): number[] {
  const first = Math.round(Math.log10(low));
  const last = Math.round(Math.log10(high));
  const step = Math.max(1, Math.ceil((last - first) / Math.max(1, most - 1)));
  const out: number[] = [];
  for (let k = first; k <= last; k += step) out.push(parseFloat((10 ** k).toPrecision(12)));
  if (out[out.length - 1] !== parseFloat((10 ** last).toPrecision(12))) out.push(parseFloat((10 ** last).toPrecision(12)));
  return out;
}

/** The vertical scale of a chart: its ends, whether it is logarithmic, and the numbers written beside it. */
export function chartScale(s: PlotState): { yMin: number; yMax: number; log: boolean; ticks: number[] } {
  const extent = s.extent;
  const refs = s.referenceRange;
  if (s.logY) {
    let low = s.yRange?.min ?? Infinity;
    let high = s.yRange?.max ?? -Infinity;
    if (!s.yRange) {
      // Only positive values have a place on a logarithmic scale.
      for (const series of s.series) for (const [, y] of series.points) if (y > 0) [low, high] = [Math.min(low, y), Math.max(high, y)];
      if (refs && refs.min > 0) [low, high] = [Math.min(low, refs.min), Math.max(high, refs.max)];
      if (!Number.isFinite(low)) [low, high] = [1, 10];
      low = 10 ** Math.floor(Math.log10(low) + 1e-9);
      high = 10 ** Math.ceil(Math.log10(high) - 1e-9);
      if (high <= low) high = low * 10;
      low = parseFloat(low.toPrecision(12));
      high = parseFloat(high.toPrecision(12));
      return { yMin: low, yMax: high, log: true, ticks: decades(low, high) };
    }
    if (low <= 0) low = high / 1000;
    return { yMin: low, yMax: high, log: true, ticks: [low, high] };
  }
  if (s.yRange) return { yMin: s.yRange.min, yMax: s.yRange.max, log: false, ticks: [s.yRange.min, s.yRange.max] };
  let low = extent?.yMin ?? refs?.min ?? 0;
  let high = extent?.yMax ?? refs?.max ?? 1;
  if (refs) [low, high] = [Math.min(low, refs.min), Math.max(high, refs.max)];
  const scale = extent || refs ? verticalScale(low, high) : { yMin: 0, yMax: 1 };
  return { ...scale, log: false, ticks: [scale.yMin, scale.yMax] };
}

/** The positions a series is drawn through: its points, or for a step function, the corners of the steps. */
export function stepCorners(points: [number, number][]): [number, number][] {
  const out: [number, number][] = [];
  points.forEach(([x, y], k) => {
    if (k > 0) out.push([x, points[k - 1][1]]);
    out.push([x, y]);
  });
  return out;
}

export class PlotView implements SceneView {
  readonly group = new THREE.Group();
  /** Everything drawn, shifted so that the chart and its margins are centred together. */
  private readonly inner = new THREE.Group();
  private readonly box: { xMin: number; xMax: number; yMin: number; yMax: number };
  private readonly log: boolean;
  private readonly axes: THREE.LineSegments<THREE.BufferGeometry, THREE.LineBasicMaterial>;
  private readonly sphere = new THREE.SphereGeometry(0.11, 16, 12);
  private readonly series: SeriesVisual[] = [];
  private readonly references = new Map<string, ReferenceVisual>();
  private readonly labels: CSS2DObject[] = [];
  private theme!: Theme;
  private last: PlotState | null = null;
  /** Room left of the chart for the numbers on its axis, and right of it for the names of its lines. */
  private readonly left: number;
  private readonly right: number;
  /** How each series is drawn: through its points, or as a step function. */
  private readonly styles: ('line' | 'step')[];
  /** Pixels per world unit the chart is drawn at, as the stage last said, or 0 before it has. */
  private unit = 0;

  /** `final` is the chart at the end of the trace; its extent fixes the scales. */
  constructor(final: PlotState) {
    const extent = final.extent ?? { xMin: 0, xMax: 1, yMin: 0, yMax: 1 };
    const scale = chartScale(final);
    this.log = scale.log;
    this.box = {
      xMin: extent.xMin,
      xMax: extent.xMax > extent.xMin ? extent.xMax : extent.xMin + 1,
      yMin: scale.yMin,
      yMax: scale.yMax,
    };
    this.styles = final.series.map((s) => s.style ?? 'line');
    this.group.add(this.inner);

    const left = -WIDTH / 2;
    const bottom = -HEIGHT / 2;
    const corners = [left, bottom + HEIGHT, 0, left, bottom, 0, left, bottom, 0, left + WIDTH, bottom, 0];
    const geometry = new THREE.BufferGeometry();
    geometry.setAttribute('position', new THREE.BufferAttribute(new Float32Array(corners), 3));
    this.axes = new THREE.LineSegments(geometry, new THREE.LineBasicMaterial());
    this.inner.add(this.axes);

    const text = (content: string, x: number, y: number, className: string, anchor: 'centre' | 'right' | 'left' = 'centre') => {
      const object = label(className, content);
      object.position.set(x, y, 0);
      // The numbers beside the vertical axis end at the same place, so a long one cannot run into it.
      if (anchor === 'right') object.center.set(1, 0.5);
      if (anchor === 'left') object.center.set(0, 0.5);
      this.inner.add(object);
      this.labels.push(object);
      return object;
    };
    const ticks = scale.ticks.map((value) => formatNumber(value));
    scale.ticks.forEach((value, k) => text(ticks[k], left - 0.2, this.yAt(value), 'ap-tick', 'right'));
    // The numbers under the ends of the horizontal axis keep within the chart's width, so the first
    // cannot meet the lowest number beside the vertical axis, nor the last a name at a line's end.
    text(formatNumber(this.box.xMin), left, bottom - 0.35, 'ap-tick', 'left');
    text(formatNumber(this.box.xMax), left + WIDTH, bottom - 0.35, 'ap-tick', 'right');
    if (final.xLabel) text(final.xLabel, 0, bottom - 0.4, 'ap-axis');
    // The axis's name starts over the numbers beside it and runs right, over the chart, so a long
    // name cannot spill out to the left.
    const widest = Math.max(...ticks.map((tick) => tick.length));
    this.left = Math.max(1.3, 0.45 + TICK_CHAR * widest);
    if (final.yLabel) this.yTitle = text(final.yLabel, left - Math.min(this.left - 0.15, 0.2 + TICK_CHAR * widest), bottom + HEIGHT + 0.6, 'ap-axis', 'left');

    // A name starts 0.25 to the right of its line's end; each character of the code font is about 0.22 wide.
    const names = [...final.series.map((s) => s.name), ...Object.keys(final.references ?? {})];
    const longest = Math.max(0, ...names.map((name) => name.length));
    this.right = Math.max(1.3, 0.55 + NAME_CHAR * longest);
    this.inner.position.x = (this.left - this.right) / 2;
    final.series.forEach((s) => {
      const line = new Line2(new LineGeometry(), new LineMaterial({ worldUnits: true, linewidth: LINE }));
      line.visible = false;
      const head = new THREE.Mesh(this.sphere, new THREE.MeshBasicMaterial());
      head.visible = false;
      const name = label('ap-series', s.name);
      name.visible = false;
      const leader = this.leader();
      this.inner.add(line, head, name, leader);
      this.series.push({ line, head, name, leader, count: -1, target: new THREE.Vector3() });
    });
  }

  private leader(): THREE.Line<THREE.BufferGeometry, THREE.LineBasicMaterial> {
    const geometry = new THREE.BufferGeometry();
    geometry.setAttribute('position', new THREE.BufferAttribute(new Float32Array(6), 3));
    const line = new THREE.Line(geometry, new THREE.LineBasicMaterial({ transparent: true, opacity: 0.6 }));
    line.visible = false;
    return line;
  }

  /** The name of the vertical axis, over its top. */
  private yTitle: CSS2DObject | null = null;

  size(): { width: number; height: number } {
    return { width: WIDTH + this.left + this.right, height: HEIGHT + 1.9 };
  }

  setTheme(theme: Theme): void {
    this.theme = theme;
    this.axes.material.color.set(theme.idleLow);
    this.series.forEach((visual, k) => {
      const color = theme.groups[k % theme.groups.length];
      visual.line.material.color.set(color);
      visual.head.material.color.set(color);
      visual.leader.material.color.set(color);
      visual.name.element.style.color = color;
    });
    for (const reference of this.references.values()) this.paintReference(reference);
  }

  private paintReference(reference: ReferenceVisual): void {
    if (!this.theme) return;
    reference.line.material.color.set(this.theme.idleHigh);
    reference.leader.material.color.set(this.theme.idleHigh);
  }

  /** Height in the chart of a value, on the chart's scale (clamped to it). */
  private yAt(y: number): number {
    const b = this.box;
    let t: number;
    if (this.log) t = y > 0 ? (Math.log10(y) - Math.log10(b.yMin)) / (Math.log10(b.yMax) - Math.log10(b.yMin)) : 0;
    else t = (y - b.yMin) / (b.yMax - b.yMin);
    return (Math.max(0, Math.min(1, t)) - 0.5) * HEIGHT;
  }

  private at(x: number, y: number, out: THREE.Vector3): THREE.Vector3 {
    const b = this.box;
    return out.set(((x - b.xMin) / (b.xMax - b.xMin) - 0.5) * WIDTH, this.yAt(y), 0.02);
  }

  sync(structure: Structure): void {
    const s = structure as PlotState;
    this.last = s;
    const point = new THREE.Vector3();
    s.series.forEach((series, k) => {
      const visual = this.series[k];
      if (!visual || visual.count === series.points.length) return;
      const grew = series.points.length === visual.count + 1;
      visual.count = series.points.length;
      visual.line.visible = series.points.length >= 2;
      visual.head.visible = series.points.length >= 1;
      // A single series needs no name beside it: the axis label already says what it is.
      visual.name.visible = series.points.length >= 1 && s.series.length > 1;
      if (series.points.length >= 2) {
        const positions: number[] = [];
        const corners = this.styles[k] === 'step' ? stepCorners(series.points) : series.points;
        for (const [x, y] of corners) {
          this.at(x, y, point);
          positions.push(point.x, point.y, point.z);
        }
        visual.line.geometry.dispose();
        visual.line.geometry = new LineGeometry();
        visual.line.geometry.setPositions(positions);
      }
      if (series.points.length >= 1) {
        const [x, y] = series.points[series.points.length - 1];
        this.at(x, y, visual.target);
        if (!grew) visual.head.position.copy(visual.target);
      }
    });
    this.syncReferences(s);
    this.placeNames();
  }

  /** The stage draws the chart at `unit` pixels per world unit: the names may need to move further apart. */
  setDensity(unit: number): void {
    if (Math.abs(unit - this.unit) < 0.01 * Math.max(unit, 1)) return;
    this.unit = unit;
    // The axis's name keeps a line of text clear of a series name at the top of the chart, at the
    // size the text is drawn: on a small chart that is more than its usual 0.6.
    if (this.yTitle && unit > 0) this.yTitle.position.y = HEIGHT / 2 + Math.max(0.6, 15 / unit);
    if (this.last) this.placeNames();
  }

  /**
   * Names of series that end close together, and of reference lines, are moved apart, each as
   * little as it can be, with a thin leader back to its line if it had to move. They are kept a
   * line of text apart at the size they are drawn, which on a small chart is more than NAME_GAP.
   */
  private placeNames(): void {
    const gap = this.unit > 0 ? Math.max(NAME_GAP, NAME_GAP_PIXELS / this.unit) : NAME_GAP;
    const placed: Placed[] = [];
    for (const visual of this.series) {
      if (visual.count >= 1 && visual.name.visible) placed.push({ name: visual.name, leader: visual.leader, x: visual.target.x, y: visual.target.y });
      else visual.leader.visible = false;
    }
    for (const reference of this.references.values()) {
      if (reference.y !== null) placed.push({ name: reference.name, leader: reference.leader, x: WIDTH / 2, y: reference.y });
    }
    const heights = spreadLabels(placed.map((p) => p.y), gap, -HEIGHT / 2 - 0.3, HEIGHT / 2 + 0.3);
    placed.forEach((p, k) => {
      const moved = Math.abs(heights[k] - p.y) > 0.06;
      const gapX = moved ? 0.42 : 0.25;
      p.name.position.set(p.x + gapX, heights[k], 0);
      p.leader.visible = moved;
      if (moved) {
        const positions = p.leader.geometry.getAttribute('position') as THREE.BufferAttribute;
        positions.setXYZ(0, p.x + 0.12, p.y, 0.01);
        positions.setXYZ(1, p.x + gapX - 0.06, heights[k], 0.01);
        positions.needsUpdate = true;
        p.leader.geometry.computeBoundingSphere();
      }
    });
  }

  private syncReferences(s: PlotState): void {
    const wanted = s.references ?? {};
    for (const [name, y] of Object.entries(wanted)) {
      let reference = this.references.get(name);
      if (!reference) {
        const geometry = new THREE.BufferGeometry();
        geometry.setAttribute('position', new THREE.BufferAttribute(new Float32Array([-WIDTH / 2, 0, 0.01, WIDTH / 2, 0, 0.01]), 3));
        const line = new THREE.Line(geometry, new THREE.LineDashedMaterial({ dashSize: 0.18, gapSize: 0.12, transparent: true, opacity: 0.85 }));
        line.computeLineDistances();
        const text = label('ap-series ap-reference', name);
        const leader = this.leader();
        this.inner.add(line, text, leader);
        reference = { line, name: text, leader, y: null };
        this.references.set(name, reference);
        this.paintReference(reference);
      }
      reference.y = this.yAt(y);
      reference.line.position.y = reference.y;
      reference.line.visible = true;
      reference.name.visible = true;
      setText(reference.name, name);
    }
    for (const [name, reference] of this.references) {
      if (name in wanted) continue;
      reference.y = null;
      reference.line.visible = false;
      reference.name.visible = false;
      reference.leader.visible = false;
    }
  }

  update(dt: number, rate: number): void {
    if (!this.last) return;
    for (const visual of this.series) {
      visual.head.position.x = damp(visual.head.position.x, visual.target.x, 10 * rate, dt);
      visual.head.position.y = damp(visual.head.position.y, visual.target.y, 10 * rate, dt);
      visual.head.position.z = 0.04;
    }
  }

  dispose(): void {
    for (const visual of this.series) {
      visual.line.geometry.dispose();
      visual.line.material.dispose();
      visual.head.material.dispose();
      visual.leader.geometry.dispose();
      visual.leader.material.dispose();
      removeLabel(visual.name);
    }
    for (const reference of this.references.values()) {
      reference.line.geometry.dispose();
      reference.line.material.dispose();
      reference.leader.geometry.dispose();
      reference.leader.material.dispose();
      removeLabel(reference.name);
    }
    for (const object of this.labels) removeLabel(object);
    this.axes.geometry.dispose();
    this.axes.material.dispose();
    this.sphere.dispose();
  }
}

/**
 * The ends of a chart's vertical scale for values from `low` to `high`. It starts at zero when the
 * numbers allow, so heights compare honestly; but values bunched far from zero (convergents near
 * 3.14, say) would draw as a flat line, so then the scale spans just them, out to round numbers.
 */
export function verticalScale(low: number, high: number): { yMin: number; yMax: number } {
  const span = high - low;
  if (low > 0 && span > 0 && span < 0.25 * high) {
    const step = 10 ** Math.floor(Math.log10(span));
    const round = (value: number): number => parseFloat(value.toPrecision(12));
    return { yMin: round(Math.floor(low / step) * step), yMax: round(Math.ceil(high / step) * step) };
  }
  return {
    yMin: low >= 0 ? 0 : low,
    yMax: high > Math.min(0, low) ? high : low + 1,
  };
}
