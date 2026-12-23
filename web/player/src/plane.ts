// State for points in a plane and for line charts, and the events that change them.

import type { TraceEvent } from './trace';

export interface PlanePoint {
  id: number;
  x: number;
  y: number;
  label: string | null;
  shape: string;
  state: string | null;
  group: number | null;
}

export interface PlanePath {
  points: [number, number][];
  closed: boolean;
  state: string | null;
  /** Goes up each time the path changes, so a view can tell without comparing positions. */
  revision: number;
  /** Set for a closed path whose inside is shaded in its colour. */
  fill?: boolean;
}

export interface PlaneField {
  cols: number;
  rows: number;
  /** Row-major from (xMin, yMin), x varying fastest. */
  values: number[];
  relief: boolean;
  /** The ends of the colour scale: the field's own smallest and largest values, or the fixed scale the trace gave. */
  min: number;
  max: number;
  /** Whether `min` and `max` were given by the trace (`lo`, `hi`), so colours mean the same in every field. */
  fixed?: boolean;
  revision: number;
}

export interface PlaneState {
  kind: 'plane';
  id: string;
  xMin: number;
  xMax: number;
  yMin: number;
  yMax: number;
  xLabel: string | null;
  yLabel: string | null;
  field: PlaneField | null;
  /** The points there are now, in the order they were added. */
  points: PlanePoint[];
  paths: Record<string, PlanePath>;
  revisions: number;
}

export interface PlotSeries {
  name: string;
  points: [number, number][];
  /** `step` draws the series as a step function: level until the next point, then straight up or down. */
  style?: 'line' | 'step';
}

export interface PlotState {
  kind: 'plot';
  id: string;
  xLabel: string | null;
  yLabel: string | null;
  series: PlotSeries[];
  /** The smallest box holding every point so far, or null while there are none. */
  extent: { xMin: number; xMax: number; yMin: number; yMax: number } | null;
  /** A logarithmic vertical axis. */
  logY?: boolean;
  /** A vertical range fixed by the trace, used instead of one fitted to the points. */
  yRange?: { min: number; max: number };
  /** Named horizontal lines, such as a threshold or a target, by name, in the order they were first drawn. */
  references?: Record<string, number>;
  /** The lowest and highest any reference line has been so far, so a chart's scale can include them. */
  referenceRange?: { min: number; max: number };
}

export function emptyPlane(e: TraceEvent): PlaneState {
  return {
    kind: 'plane',
    id: e.id,
    xMin: e.x_min,
    xMax: e.x_max,
    yMin: e.y_min,
    yMax: e.y_max,
    xLabel: e.x_label ?? null,
    yLabel: e.y_label ?? null,
    field: null,
    points: [],
    paths: {},
    revisions: 0,
  };
}

export function emptyPlot(e: TraceEvent): PlotState {
  const styles: unknown[] | null = Array.isArray(e.styles) ? e.styles : null;
  const plot: PlotState = {
    kind: 'plot',
    id: e.id,
    xLabel: e.x_label ?? null,
    yLabel: e.y_label ?? null,
    series: (e.series as string[]).map((name, k) => (styles?.[k] === 'step' ? { name, points: [], style: 'step' } : { name, points: [] })),
    extent: null,
  };
  if (e.y_scale === 'log') plot.logY = true;
  if (typeof e.y_min === 'number' && typeof e.y_max === 'number' && e.y_max > e.y_min) plot.yRange = { min: e.y_min, max: e.y_max };
  return plot;
}

export function findPoint(s: PlaneState, id: number): PlanePoint | undefined {
  return s.points.find((p) => p.id === id);
}

/** Whether a path's points are all one point (or there is only one), so that it has no length to draw. */
export function collapsed(points: readonly [number, number][]): boolean {
  if (points.length === 0) return false;
  const [x, y] = points[0];
  const tiny = 1e-9 * Math.max(1, Math.abs(x), Math.abs(y));
  return points.every(([px, py]) => Math.abs(px - x) <= tiny && Math.abs(py - y) <= tiny);
}

/**
 * How a field is coloured. `picture`: a field on a fixed scale in a plane without axes, such as
 * an image, in shades of grey. `diverging`: a field on a fixed scale that spans zero about evenly,
 * such as a signed error, from one hue through dark (or light) at zero to another. Otherwise
 * `sequential`, the theme's usual ramp.
 */
export type RampKind = 'sequential' | 'picture' | 'diverging';

export function rampKind(s: { xLabel: string | null; yLabel: string | null; field: PlaneField | null }): RampKind {
  const f = s.field;
  if (!f || !f.fixed || f.relief) return 'sequential';
  if (f.min < 0 && f.max > 0 && Math.min(-f.min, f.max) >= 0.6 * Math.max(-f.min, f.max)) return 'diverging';
  if (!s.xLabel && !s.yLabel) return 'picture';
  return 'sequential';
}

/** Where a value falls on its field's ramp, from 0 to 1 (not clamped). A diverging ramp has zero in the middle. */
export function rampPosition(kind: RampKind, f: { min: number; max: number }, value: number): number {
  if (kind === 'diverging') return 0.5 + value / (2 * (Math.max(-f.min, f.max) || 1));
  return (value - f.min) / (f.max - f.min || 1);
}

/** The field's value at a position, interpolated between the four lattice points around it. */
export function fieldAt(s: PlaneState, x: number, y: number): number {
  const f = s.field;
  if (!f) return 0;
  const u = Math.max(0, Math.min(1, (x - s.xMin) / (s.xMax - s.xMin || 1))) * (f.cols - 1);
  const v = Math.max(0, Math.min(1, (y - s.yMin) / (s.yMax - s.yMin || 1))) * (f.rows - 1);
  const c = Math.min(f.cols - 2, Math.floor(u));
  const r = Math.min(f.rows - 2, Math.floor(v));
  const fu = u - c;
  const fv = v - r;
  const at = (rr: number, cc: number) => f.values[rr * f.cols + cc];
  return (
    at(r, c) * (1 - fu) * (1 - fv) + at(r, c + 1) * fu * (1 - fv) + at(r + 1, c) * (1 - fu) * fv + at(r + 1, c + 1) * fu * fv
  );
}

/** Apply a `plane.*` event. Returns the name of the counter it adds to, if any. */
export function applyPlane(s: PlaneState, e: TraceEvent): string | null {
  switch (e.op) {
    case 'plane.field': {
      const values: number[] = e.values;
      let min = Infinity;
      let max = -Infinity;
      for (const v of values) {
        if (v < min) min = v;
        if (v > max) max = v;
      }
      if (typeof e.lo === 'number' && typeof e.hi === 'number' && e.hi > e.lo) {
        s.field = { cols: e.cols, rows: e.rows, values, relief: !!e.relief, min: e.lo, max: e.hi, fixed: true, revision: ++s.revisions };
      } else {
        s.field = { cols: e.cols, rows: e.rows, values, relief: !!e.relief, min, max, revision: ++s.revisions };
      }
      return null;
    }
    case 'plane.add':
      s.points.push({ id: e.point, x: e.x, y: e.y, label: e.label ?? null, shape: e.shape ?? 'dot', state: null, group: null });
      return null;
    case 'plane.move': {
      const p = findPoint(s, e.point);
      if (p) {
        p.x = e.x;
        p.y = e.y;
      }
      return null;
    }
    case 'plane.remove': {
      const gone = new Set<number>(e.points);
      s.points = s.points.filter((p) => !gone.has(p.id));
      return null;
    }
    case 'plane.mark':
      for (const id of e.points as number[]) {
        const p = findPoint(s, id);
        if (p) p.state = e.state === 'idle' ? null : e.state;
      }
      return null;
    case 'plane.group': {
      const p = findPoint(s, e.point);
      if (p) p.group = e.group ?? null;
      return null;
    }
    case 'plane.probe':
      return 'evaluations';
    case 'plane.path':
      if ((e.points as unknown[]).length === 0) delete s.paths[e.name];
      else if (e.fill) s.paths[e.name] = { points: e.points, closed: true, state: e.state ?? null, revision: ++s.revisions, fill: true };
      else s.paths[e.name] = { points: e.points, closed: !!e.closed, state: e.state ?? null, revision: ++s.revisions };
      return null;
    case 'plane.extend': {
      const path = s.paths[e.name] ?? { points: [], closed: false, state: null, revision: 0 };
      // A new array, so that states cloned earlier keep the path as it was then.
      s.paths[e.name] = { ...path, points: [...path.points, [e.x, e.y]], revision: ++s.revisions };
      return null;
    }
  }
  return null;
}

export function applyPlot(s: PlotState, e: TraceEvent): void {
  if (e.op === 'plot.reference') {
    // A new object each time, so that states cloned earlier keep the lines they had.
    const references = { ...(s.references ?? {}) };
    if (typeof e.y === 'number') {
      references[e.name] = e.y;
      const range = s.referenceRange;
      s.referenceRange = range ? { min: Math.min(range.min, e.y), max: Math.max(range.max, e.y) } : { min: e.y, max: e.y };
    } else {
      delete references[e.name];
    }
    s.references = references;
    return;
  }
  if (e.op !== 'plot.add') return;
  const series = s.series.find((candidate) => candidate.name === e.series);
  if (!series) return;
  series.points.push([e.x, e.y]);
  const box = s.extent;
  s.extent = box
    ? { xMin: Math.min(box.xMin, e.x), xMax: Math.max(box.xMax, e.x), yMin: Math.min(box.yMin, e.y), yMax: Math.max(box.yMax, e.y) }
    : { xMin: e.x, xMax: e.x, yMin: e.y, yMax: e.y };
}

/**
 * A number for a caption: integers exactly as they are, others to four significant figures and
 * never in exponent notation (at most eight decimals, so 2.1e-6 reads 0.0000021). A value that
 * is zero at that precision, such as the rounding error 1.7e-17, reads 0.
 */
export function formatNumber(value: unknown): string {
  if (typeof value === 'number' && Number.isInteger(value) && Math.abs(value) >= 1e21) return value.toLocaleString('en-US', { useGrouping: false });
  if (typeof value !== 'number' || !Number.isFinite(value) || Number.isInteger(value)) return String(value);
  const decimals = Math.max(0, Math.min(8, 3 - Math.floor(Math.log10(Math.abs(value)))));
  const text = value.toFixed(decimals).replace(/(\.\d*?)0+$/, '$1').replace(/\.$/, '');
  return /^-?0$/.test(text) ? '0' : text;
}

/** A point's name to be placed beside it: where the point is, how big the name and the point are, and the side it has now. */
export interface Tag {
  x: number;
  y: number;
  /** Half the width and half the height of the name. */
  half: number;
  tall: number;
  /** The point's radius, and how far above or below it the middle of the name goes. */
  radius: number;
  lift: number;
  /** 0 above, 1 below, 2 to the right, 3 to the left. */
  side: number;
}

/** Where the middle of a tag's name is when the name is on `side` of its point. */
export function tagCentre(tag: Tag, side: number): { x: number; y: number } {
  if (side === 1) return { x: tag.x, y: tag.y - tag.lift };
  if (side === 2) return { x: tag.x + tag.radius * 1.6 + tag.half, y: tag.y };
  if (side === 3) return { x: tag.x - tag.radius * 1.6 - tag.half, y: tag.y };
  return { x: tag.x, y: tag.y + tag.lift };
}

/**
 * A side for each name, so that names near one another do not lie on top of one another or on a
 * point. A name goes above its point unless that place is taken; it keeps the side it has while
 * that side is free, so names do not jump about as points move. With no free side it stays put.
 */
export function placeTags(tags: readonly Tag[]): number[] {
  const boxes: { x: number; y: number; half: number; tall: number }[] = [];
  const hits = (x: number, y: number, half: number, tall: number, k: number): boolean =>
    boxes.some((box) => Math.abs(box.x - x) < box.half + half && Math.abs(box.y - y) < box.tall + tall) ||
    tags.some((other, j) => j !== k && Math.abs(other.x - x) < other.radius + half && Math.abs(other.y - y) < other.radius + tall);
  return tags.map((tag, k) => {
    let chosen = tag.side;
    for (const side of [tag.side, 0, 1, 2, 3]) {
      const at = tagCentre(tag, side);
      if (!hits(at.x, at.y, tag.half, tag.tall, k)) {
        chosen = side;
        break;
      }
    }
    const at = tagCentre(tag, chosen);
    boxes.push({ x: at.x, y: at.y, half: tag.half, tall: tag.tall });
    return chosen;
  });
}
