// How the views on a shared stage are sized and placed. Pure functions, so they can be tested.
//
// Each view has a natural size in world units and a density: the pixels per world unit at
// which its text is comfortable to read. With one camera for everything, a large graph or
// plane beside a table of numbers forces the table down to the graph's scale and its text
// becomes unreadable. Here every view gets a scale of its own instead: views whose text
// would be too small are drawn larger, up to their readable density, and the big views give
// up the room for it. When even that does not fit, every view shrinks below its readable
// density, the pictures (graphs, trees, planes) faster than the tables and strings of text,
// whose small print is lost first.

export interface Box {
  width: number;
  height: number;
}

/** World units between views, at the scale of the least magnified view. */
export const VIEW_GAP = 1.2;
/** Space left around the arrangement, as a factor of its size. */
export const MARGIN = 1.06;
/** More columns have to be clearly better: one column reads top to bottom, in the order things were made. */
const COLUMNS_PENALTY = 0.85;
/** Taking views out of the order they were made has to be clearly better again. */
const REORDER_PENALTY = 0.9;

export interface Arrangement {
  width: number;
  height: number;
  columns: number;
  positions: { x: number; y: number }[];
}

/** Every way of writing n as an ordered sum: [3], [1, 2], [2, 1], [1, 1, 1] for n = 3. */
export function splits(n: number): number[][] {
  if (n <= 0) return [];
  const out: number[][] = [[n]];
  for (let first = 1; first < n; first++) for (const rest of splits(n - first)) out.push([first, ...rest]);
  return out;
}

/** The columns of a split: [1, 2] is [[0], [1, 2]]. */
export function columnsOf(split: number[]): number[][] {
  let from = 0;
  return split.map((count) => Array.from({ length: count }, () => from++));
}

/**
 * Every way of putting views 0…n-1 into columns, each column top to bottom in the order the views
 * were made, and the columns left to right in the order of their first view. Those that keep the
 * views in order (the splits) come first.
 */
export function groupings(n: number): number[][][] {
  const contiguous = splits(n).map(columnsOf);
  const seen = new Set(contiguous.map((columns) => JSON.stringify(columns)));
  const out = [...contiguous];
  const build = (k: number, columns: number[][]): void => {
    if (k === n) {
      const key = JSON.stringify(columns);
      if (!seen.has(key)) {
        seen.add(key);
        out.push(columns.map((column) => [...column]));
      }
      return;
    }
    for (const column of columns) {
      column.push(k);
      build(k + 1, columns);
      column.pop();
    }
    columns.push([k]);
    build(k + 1, columns);
    columns.pop();
  };
  // Beyond a handful of views there are too many ways; the splits will do.
  if (n <= 6) build(0, []);
  return out;
}

/** Whether columns keep the views in the order they were made, left to right and top to bottom. */
function inOrder(columns: number[][]): boolean {
  return columns.flat().every((view, k) => view === k);
}

/** Stack the views in the given columns of view indices, with every column centred vertically. */
export function arrange(sizes: Box[], columns: number[][], gap = VIEW_GAP): Arrangement {
  const stacks = columns.map((views) => ({
    views,
    width: Math.max(...views.map((k) => sizes[k].width)),
    height: views.reduce((sum, k) => sum + sizes[k].height, 0) + gap * (views.length - 1),
  }));
  const width = Math.max(1, stacks.reduce((sum, c) => sum + c.width, 0) + gap * Math.max(0, stacks.length - 1));
  const height = Math.max(1, ...stacks.map((c) => c.height));
  const positions: { x: number; y: number }[] = sizes.map(() => ({ x: 0, y: 0 }));
  let left = -width / 2;
  for (const stack of stacks) {
    let top = stack.height / 2;
    for (const k of stack.views) {
      positions[k] = { x: left + stack.width / 2, y: top - sizes[k].height / 2 };
      top -= sizes[k].height + gap;
    }
    left += stack.width + gap;
  }
  return { width, height, columns: stacks.length, positions };
}

/**
 * The pixels per world unit of each view for one value of `t`, the single knob the layout turns.
 * Up to t = 1 every view is drawn at the share t ** yields[k] of its readable density: a view
 * that yields 0.5 shrinks half as fast, in proportion, as one that yields 1. Past t = 1, every
 * view is drawn at least at its readable density and at least at the common density t - 1: the
 * views whose text is already large enough at that density keep one scale, as on a stage of one
 * view, and the rest are magnified just enough to be read.
 */
export function densities(readable: number[], t: number, yields: number[] = []): number[] {
  return readable.map((r, k) => (t <= 1 ? r * t ** (yields[k] ?? 1) : Math.max(t - 1, r)));
}

/** Whether views drawn at these densities fit a stage of `room` pixels when put in these columns. */
function fits(sizes: Box[], u: number[], split: number[][], room: Box): boolean {
  const least = Math.min(...u);
  const pixels = sizes.map((s, k) => ({ width: s.width * u[k], height: s.height * u[k] }));
  const a = arrange(pixels, split, VIEW_GAP * least);
  return a.width * MARGIN <= room.width && a.height * MARGIN <= room.height;
}

/** The largest t at which the views fit in these columns, found by bisection (fitting only gets harder as t grows). */
function largest(sizes: Box[], readable: number[], yields: number[], split: number[][], room: Box): number {
  let lo = 0;
  let hi = 1 + Math.max(room.width, room.height) / Math.min(...sizes.map((s) => Math.min(s.width, s.height)).map((x) => Math.max(x, 1e-3)));
  if (fits(sizes, densities(readable, hi, yields), split, room)) return hi;
  for (let k = 0; k < 48; k++) {
    const mid = (lo + hi) / 2;
    if (fits(sizes, densities(readable, mid, yields), split, room)) lo = mid;
    else hi = mid;
  }
  return lo;
}

/**
 * Whether a layout at `candidate` beats one at `best`. It has to be clearly better to beat a single
 * column, and better still to beat one that keeps the views in the order they were made.
 */
function better(candidate: number, best: number, single: boolean, reorders: boolean): boolean {
  // Getting every view to its readable density matters more than anything else.
  if ((candidate > 1) !== (best > 1)) return candidate > best;
  const measure = (t: number) => (t > 1 ? t - 1 : t);
  return measure(candidate) * (single ? COLUMNS_PENALTY : 1) * (reorders ? REORDER_PENALTY : 1) > measure(best);
}

export interface Balance {
  /** The side-by-side columns, each a list of view indices from top to bottom. */
  columns: number[][];
  /** Each view's scale, relative to the least magnified view, which keeps scale 1. */
  scales: number[];
  /** Pixels per world unit at scale 1, as planned. */
  density: number;
}

/**
 * Choose the columns and each view's scale for a stage of `room` pixels. `readable` gives, for
 * each view, the pixels per world unit at which its text is comfortable to read, and `yields`
 * how readily it gives that up when there is not room for every view (1 unless given; see
 * `densities`). A single view, and views that all read well at one scale, get scale 1: the
 * stage looks as it always did.
 */
export function balance(sizes: Box[], readable: number[], room: Box, yields: number[] = []): Balance {
  const n = sizes.length;
  if (n === 0) return { columns: [], scales: [], density: 1 };
  const need = readable.map((r) => (Number.isFinite(r) && r > 0 ? r : 1));
  const give = sizes.map((_, k) => (Number.isFinite(yields[k]) && yields[k] > 0 ? yields[k] : 1));
  const all = groupings(n);
  let best = { columns: all[0], t: largest(sizes, need, give, all[0], room) };
  for (const columns of all.slice(1)) {
    const t = largest(sizes, need, give, columns, room);
    if (better(t, best.t, best.columns.length === 1, !inOrder(columns) && inOrder(best.columns))) best = { columns, t };
  }
  const u = densities(need, best.t, give);
  const least = Math.min(...u);
  return { columns: best.columns, scales: u.map((x) => x / least), density: least };
}
