// How the views on a shared stage are sized and placed. Pure functions, so they can be tested.
//
// Each view has a natural size in world units and a density: the pixels per world unit at
// which its text is comfortable to read. With one camera for everything, a large graph or
// plane beside a table of numbers forces the table down to the graph's scale and its text
// becomes unreadable. Here every view gets a scale of its own instead: views whose text
// would be too small are drawn larger, up to their readable density, and the big views give
// up the room for it. When even that does not fit, every view shrinks below its readable
// density, the pictures (graphs, trees, planes) faster than the tables and strings of text,
// whose small print is lost first. One view that would take more than a fair share of the
// stage at its readable density (a tall network beside a small table) is asked for less first,
// so that it alone cannot shrink every other view below what can be read.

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

/** How many times its own width a view's names need when it is drawn at this many pixels per world unit. */
export type Wants = (view: number, density: number) => number;

/**
 * Choose the columns and each view's scale for a stage of `room` pixels. `readable` gives, for
 * each view, the pixels per world unit at which its text is comfortable to read, and `yields`
 * how readily it gives that up when there is not room for every view (1 unless given; see
 * `densities`). A single view, and views that all read well at one scale, get scale 1: the
 * stage looks as it always did. `wants` tells of names that need more width than the drawing has:
 * an arrangement in which they would run into one another is given up for one with room for them.
 */
export function balance(sizes: Box[], readable: number[], room: Box, yields: number[] = [], wants: Wants = () => 1): Balance {
  const n = sizes.length;
  if (n === 0) return { columns: [], scales: [], density: 1 };
  const need = readable.map((r) => (Number.isFinite(r) && r > 0 ? r : 1));
  const give = sizes.map((_, k) => (Number.isFinite(yields[k]) && yields[k] > 0 ? yields[k] : 1));
  let best = choose(sizes, need, give, room);
  let asked = need;
  // When not every view can be read, a view that asks for more than a fair share of the stage is
  // what holds the others down: ask less of it, and use that if it lets the others be read better.
  if (best.t < 1 && n > 1) {
    const fair = fairShares(sizes, need, room, give);
    if (fair.some((r, k) => r < need[k])) {
      const second = choose(sizes, fair, give, room);
      if (second.t > best.t) {
        best = second;
        asked = fair;
      }
    }
  }
  let columns = best.columns;
  let u = fill(sizes, densities(asked, best.t, give), need, give, columns, room);
  // Two arrangements can be held to the same size by one view and differ in the room they leave the
  // others. Among those that are about as good, take the one in which the views are read best once
  // each has grown into the room it has; it has to be clearly better to change the first choice.
  if (best.t < 1 && n > 1) {
    let mark = legibility(u, need) * 1.06;
    for (const other of n > 5 ? splits(n).map(columnsOf) : groupings(n)) {
      const t = largest(sizes, asked, give, other, room);
      if (t < best.t * NEARLY) continue;
      const filled = fill(sizes, densities(asked, t, give), need, give, other, room);
      const score = legibility(filled, need) * (other.length === 1 ? 1 : COLUMNS_PENALTY / 0.9) * (inOrder(other) ? 1 : REORDER_PENALTY);
      if (score > mark) {
        mark = score;
        u = filled;
        columns = other;
      }
    }
  }
  if (n > 1) {
    const worth = (among: number[][], drawn: number[]) => legibility(drawn, need) * elbowRoom(sizes, drawn, among, room, wants);
    if (elbowRoom(sizes, u, columns, room, wants) < 0.95) {
      let mark = worth(columns, u) * 1.06;
      for (const other of n > 5 ? splits(n).map(columnsOf) : groupings(n)) {
        const t = largest(sizes, asked, give, other, room);
        const filled = fill(sizes, densities(asked, t, give), need, give, other, room);
        const score = worth(other, filled) * (inOrder(other) ? 1 : REORDER_PENALTY);
        if (score > mark) [mark, u, columns] = [score, filled, other];
      }
    }
  }
  const least = Math.min(...u);
  return { columns, scales: u.map((x) => x / least), density: least };
}

/** An arrangement is still considered when it draws the views at this part of the best one's size or more. */
const NEARLY = 0.85;

/** How well the views can be read, from 0 to 1: the typical share of its readable density a view is drawn at. */
function legibility(u: number[], need: number[]): number {
  return Math.exp(u.reduce((sum, x, k) => sum + Math.log(Math.min(1, x / need[k])), 0) / Math.max(1, u.length));
}

/**
 * Whether the names in the views have the width they need, from 1 (all of them) down: the smallest
 * share any view gets of what it wants, when the room left at the sides is split between the columns.
 */
function elbowRoom(sizes: Box[], u: number[], columns: number[][], room: Box, wants: Wants): number {
  const widths = columns.map((views) => Math.max(...views.map((k) => sizes[k].width * u[k])));
  const gaps = VIEW_GAP * Math.min(...u) * (columns.length - 1);
  const spare = Math.max(0, room.width / MARGIN - gaps - widths.reduce((sum, w) => sum + w, 0)) / columns.length;
  return Math.min(1, ...columns.flatMap((views, c) => views.map((k) => (widths[c] + spare) / (sizes[k].width * u[k]) / wants(k, u[k]))));
}

/** How much larger a view is made at each try when it is filling room left over. */
const GROW = 1.03;

/**
 * The knob the layout turns stops at the first view that has no more room: the widest of a column,
 * the tallest of the columns. The others may have room around them still. While they are drawn
 * smaller than reads well, let each grow into it, the hardest to read first. Views that were asked
 * for the same density keep one scale between them: two graphs side by side should look alike.
 */
export function fill(sizes: Box[], start: number[], need: number[], give: number[], columns: number[][], room: Box): number[] {
  let u = start;
  const groups = new Map<string, number[]>();
  start.forEach((x, k) => {
    const key = `${need[k]} ${give[k]} ${x.toFixed(4)}`;
    groups.set(key, [...(groups.get(key) ?? []), k]);
  });
  let open = [...groups.values()].filter(([k]) => u[k] < need[k]);
  while (open.length > 0) {
    open.sort((a, b) => u[a[0]] / need[a[0]] - u[b[0]] / need[b[0]]);
    const group = open[0];
    const next = [...u];
    for (const k of group) next[k] = Math.min(need[k], u[k] * GROW);
    if (fits(sizes, next, columns, room)) u = next;
    if (u !== next || u[group[0]] >= need[group[0]]) open = open.slice(1);
  }
  return u;
}

/** The best columns for these readable densities, and the largest t at which the views fit in them. */
function choose(sizes: Box[], need: number[], give: number[], room: Box): { columns: number[][]; t: number } {
  const all = groupings(sizes.length);
  let best = { columns: all[0], t: largest(sizes, need, give, all[0], room) };
  for (const columns of all.slice(1)) {
    const t = largest(sizes, need, give, columns, room);
    if (better(t, best.t, best.columns.length === 1, !inOrder(columns) && inOrder(best.columns))) best = { columns, t };
  }
  return best;
}

/** The share of the stage's area one view may ask for when there are `n`: an equal share, but never less than this. */
const FAIR_SHARE = 0.3;
/** However much room a view would take, it is never asked to read at less than this part of its readable density. */
const FAIR_FLOOR = 0.4;
/** Views that yield at least this much are pictures (graphs, networks, planes, charts) rather than print. */
const PICTURE = 0.75;

/**
 * Readable densities with every view's demand held to a fair share of the stage: for a picture
 * (a view that yields at least PICTURE), no more than an equal share of the stage's area (at
 * least FAIR_SHARE of it); for any view, no more than fits the stage on its own.
 * A tall network or a big graph beside a small table is then drawn smaller, as a picture can be,
 * rather than shrinking the table's numbers until they cannot be read.
 */
export function fairShares(sizes: Box[], readable: number[], room: Box, yields: number[] = []): number[] {
  const share = Math.max(FAIR_SHARE, 1 / Math.max(1, sizes.length)) * room.width * room.height;
  return readable.map((r, k) => {
    const { width, height } = sizes[k];
    // Tables and strings, whose print is the point, keep their claim to room; pictures give it up.
    const picture = (yields[k] ?? 1) >= PICTURE;
    const byArea = picture ? Math.sqrt(share / Math.max(1e-6, width * height)) : Infinity;
    const alone = Math.min(room.width / Math.max(1e-6, width), room.height / Math.max(1e-6, height)) / MARGIN;
    return Math.max(r * FAIR_FLOOR, Math.min(r, byArea, alone));
  });
}
