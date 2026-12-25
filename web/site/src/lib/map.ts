// The map of the catalog: what comes before what, and where each topic is drawn.
//
// Topics stand in columns. A topic's column is the length of the longest chain of topics that comes before
// it, so every link runs from left to right. Each module has a band of rows across the columns, and the
// topics with no link either way have an area of their own under the bands.
//
// Everything here is pure: the build uses it for the layout, and the page uses it to walk the links.

export interface MapTopic {
  id: string;
  title: string;
  /** The folder of its module, such as `graphs`. */
  module: string;
}

export interface Graph {
  /** Every topic, in catalog order. */
  ids: string[];
  module: Record<string, string>;
  /** The topics to understand first: direct links only. */
  before: Record<string, string[]>;
  /** The topics a topic is a direct first step for. */
  after: Record<string, string[]>;
  /** The longest chain of topics that comes before each. */
  depth: Record<string, number>;
  /** What was wrong with the data and was left out, in words for whoever builds the site. */
  warnings: string[];
}

/** The links between topics. A topic the data does not mention has nothing before it, and a warning. */
export function graph(topics: MapTopic[], prerequisites: Record<string, string[]>): Graph {
  const known = new Set(topics.map((topic) => topic.id));
  const out: Graph = { ids: topics.map((topic) => topic.id), module: {}, before: {}, after: {}, depth: {}, warnings: [] };
  for (const { id, module } of topics) {
    out.module[id] = module;
    out.after[id] = [];
  }
  for (const id of Object.keys(prerequisites)) if (!known.has(id)) out.warnings.push(`${id} has prerequisites but is not in the catalog`);
  for (const id of out.ids) {
    if (!prerequisites[id]) out.warnings.push(`${id} is not in prerequisites.json: it is shown as an entry point`);
    out.before[id] = (prerequisites[id] ?? []).filter((first) => {
      if (!known.has(first)) out.warnings.push(`${id} asks for ${first}, which is not in the catalog`);
      return known.has(first);
    });
    for (const first of out.before[id]) out.after[first].push(id);
  }
  const visiting = new Set<string>();
  const measure = (id: string): number => {
    if (out.depth[id] !== undefined) return out.depth[id];
    if (visiting.has(id)) throw new Error(`the prerequisites go round in a circle: ${[...visiting, id].join(' > ')}`);
    visiting.add(id);
    const depth = Math.max(-1, ...out.before[id].map(measure)) + 1;
    visiting.delete(id);
    return (out.depth[id] = depth);
  };
  out.ids.forEach(measure);
  return out;
}

/** Everything reached from a topic along `links`, nearest first, with how many links away each is. */
export function reach(links: Record<string, string[]>, from: string): Map<string, number> {
  const found = new Map<string, number>([[from, 0]]);
  for (const [id, distance] of found) for (const next of links[id] ?? []) if (!found.has(next)) found.set(next, distance + 1);
  found.delete(from);
  return found;
}

/** Links that say nothing new: `id` asks for `first`, which something else it asks for needs already. */
export function redundant(of: Graph): [string, string][] {
  return of.ids.flatMap((id) =>
    of.before[id]
      .filter((first) => of.before[id].some((other) => other !== first && reach(of.before, other).has(first)))
      .map((first): [string, string] => [id, first]),
  );
}

/** Whether a topic has a link to any other. */
export const linked = (of: Graph, id: string): boolean => of.before[id].length + of.after[id].length > 0;

/**
 * What to watch next: topics not yet watched for which everything directly before them has been, nearest to
 * what was watched last. A new reader gets the topics that need nothing first, the ones that open up most in front.
 * `watched` is in order, latest first.
 */
export function whatNext(of: Graph, watched: string[], most = 6): string[] {
  const seen = new Set(watched);
  const ready = of.ids.filter((id) => !seen.has(id) && linked(of, id) && of.before[id].every((first) => seen.has(first)));
  const opens = new Map(ready.map((id) => [id, reach(of.after, id).size]));
  const near = new Map<string, number>();
  const last = watched.find((id) => of.before[id]);
  if (last) {
    const both = Object.fromEntries(of.ids.map((id) => [id, [...of.before[id], ...of.after[id]]]));
    for (const [id, distance] of reach(both, last)) near.set(id, distance);
  }
  const place = new Map(of.ids.map((id, k) => [id, k]));
  const score = (id: string) => near.get(id) ?? Infinity;
  return ready
    .sort((a, b) => {
      if (score(a) !== score(b)) return score(a) - score(b);
      if (last) {
        const home = Number(of.module[b] === of.module[last]) - Number(of.module[a] === of.module[last]);
        if (home !== 0) return home;
      }
      return opens.get(b)! - opens.get(a)! || place.get(a)! - place.get(b)!;
    })
    .slice(0, most);
}

export type Direction = 'left' | 'right' | 'up' | 'down';

/**
 * Where an arrow key leads from a topic. Left goes to a topic that comes before it and right to one it opens
 * up; up and down go through the others at the same end of the link just followed. `from` is the topic the
 * last step came from, if there was one. `row` gives a topic's height on the map.
 */
export function walk(of: Graph, at: string, direction: Direction, from: string | null, row: (id: string) => number): string | null {
  const byRow = (ids: string[]) => ids.slice().sort((a, b) => row(a) - row(b));
  const nearest = (ids: string[]) => ids.reduce<string | null>((best, id) => (best === null || Math.abs(row(id) - row(at)) < Math.abs(row(best) - row(at)) ? id : best), null);
  if (direction === 'left' || direction === 'right') {
    const ends = direction === 'left' ? of.before[at] : of.after[at];
    // Back along the link just followed, if that is the way.
    return from !== null && ends.includes(from) ? from : nearest(ends);
  }
  const beside =
    from !== null && of.after[from]?.includes(at) ? of.after[from]
    : from !== null && of.before[from]?.includes(at) ? of.before[from]
    : of.before[at].length > 0 ? of.after[of.before[at][0]]
    : of.after[at].length > 0 ? of.ids.filter((id) => of.module[id] === of.module[at] && of.depth[id] === of.depth[at] && linked(of, id))
    : of.ids.filter((id) => !linked(of, id));
  const rows = byRow(beside);
  return rows[rows.indexOf(at) + (direction === 'up' ? -1 : 1)] ?? null;
}

// -- the drawing ----------------------------------------------------------------------------

export interface Spot {
  id: string;
  /** Across, in columns: a topic of depth 3 has an x from 3 up to but not including 4. */
  x: number;
  /** Down, in rows. */
  y: number;
}

export interface Band {
  module: string;
  top: number;
  bottom: number;
}

export interface Layout {
  columns: number;
  rows: number;
  spots: Spot[];
  /** The bands of the modules, from the top. */
  bands: Band[];
  /** The area of the topics with no link, with where each module's stand in it. */
  alone: { top: number; bottom: number; groups: { module: string; x: number; y: number }[] };
}

/** Rows left free between two bands, and above the area of the unlinked topics. */
const GAP = 1.6;
const GAP_ALONE = 4;
/** The unlinked topics stand this many to a column, this many rows apart. */
const ALONE_ROWS = 3;
const ALONE_STEP = 3.4;
/** Where in its column a topic stands: neighbours in a column step aside, so that their dots do not touch. */
const ASIDE = [0.16, 0.44, 0.72];
const SWEEPS = 40;

/** Modules in an order that keeps linked ones close: each in turn is moved to wherever the links are shortest. */
function bandOrder(of: Graph, modules: string[]): string[] {
  const weight = new Map<string, number>();
  for (const id of of.ids) for (const first of of.before[id]) {
    const pair = [of.module[id], of.module[first]].sort().join(' ');
    weight.set(pair, (weight.get(pair) ?? 0) + 1);
  }
  const cost = (order: string[]) => {
    let sum = 0;
    order.forEach((a, i) => order.forEach((b, j) => {
      if (i < j) sum += (j - i) * (weight.get([a, b].sort().join(' ')) ?? 0);
    }));
    return sum;
  };
  let best = modules.slice();
  let least = cost(best);
  for (let improved = true; improved; ) {
    improved = false;
    for (const module of modules) {
      const rest = best.filter((other) => other !== module);
      for (let k = 0; k <= rest.length; k++) {
        const tried = [...rest.slice(0, k), module, ...rest.slice(k)];
        const now = cost(tried);
        if (now < least) [best, least, improved] = [tried, now, true];
      }
    }
  }
  return best;
}

/**
 * Heights as close as possible to the ones wished for, in the same order, at least one row apart and between
 * `top` and `bottom`. Topics that would overlap are gathered into a block, centred on their average wish.
 */
export function spread(wishes: number[], top: number, bottom: number): number[] {
  const blocks: { sum: number; count: number }[] = [];
  wishes.forEach((wish, k) => {
    // With each wish moved up by its place, "one row apart" becomes "not above the one before".
    blocks.push({ sum: wish - k, count: 1 });
    for (;;) {
      const [a, b] = [blocks[blocks.length - 2], blocks[blocks.length - 1]];
      if (!a || a.sum / a.count <= b.sum / b.count) break;
      blocks.splice(-2, 2, { sum: a.sum + b.sum, count: a.count + b.count });
    }
  });
  const last = Math.max(top, bottom - wishes.length + 1);
  const out: number[] = [];
  for (const { sum, count } of blocks) {
    const level = Math.min(last, Math.max(top, sum / count));
    for (let k = 0; k < count; k++) out.push(level + out.length);
  }
  return out;
}

export function layout(of: Graph): Layout {
  const together = of.ids.filter((id) => linked(of, id));
  const modules = [...new Set(together.map((id) => of.module[id]))];
  const columns = Math.max(0, ...together.map((id) => of.depth[id])) + 1;

  // A band is as many rows high as its fullest column.
  const cells = new Map<string, string[][]>(modules.map((module) => [module, Array.from({ length: columns }, () => [])]));
  for (const id of together) cells.get(of.module[id])![of.depth[id]].push(id);
  const bands: Band[] = [];
  let y = 0;
  for (const module of bandOrder(of, modules)) {
    const height = Math.max(3, ...cells.get(module)!.map((cell) => cell.length));
    bands.push({ module, top: y, bottom: y + height - 1 });
    y += height - 1 + GAP;
  }

  // Start with every cell in the middle of its band, then pull each topic towards the ones it is linked to,
  // going through the columns forwards and backwards in turn.
  const row = new Map<string, number>();
  for (const { module, top, bottom } of bands) {
    for (const cell of cells.get(module)!) cell.forEach((id, k) => row.set(id, (top + bottom - cell.length + 1) / 2 + k));
  }
  for (let sweep = 0; sweep < SWEEPS; sweep++) {
    for (let step = 0; step < columns; step++) {
      const column = sweep % 2 === 0 ? step : columns - 1 - step;
      for (const { module, top, bottom } of bands) {
        const cell = cells.get(module)![column];
        const wish = new Map(cell.map((id) => {
          let [sum, weight] = [0, 0];
          for (const other of [...of.before[id], ...of.after[id]]) {
            // A link inside the band counts for more: the others leave it whatever the order.
            const pull = of.module[other] === module ? 4 : 1;
            sum += pull * Math.min(bottom, Math.max(top, row.get(other)!));
            weight += pull;
          }
          return [id, sum / weight];
        }));
        cell.sort((a, b) => wish.get(a)! - wish.get(b)! || row.get(a)! - row.get(b)!);
        spread(cell.map((id) => wish.get(id)!), top, bottom).forEach((at, k) => row.set(cell[k], at));
      }
    }
  }

  const spots: Spot[] = [];
  for (let column = 0; column < columns; column++) {
    const down = together.filter((id) => of.depth[id] === column).sort((a, b) => row.get(a)! - row.get(b)!);
    down.forEach((id, k) => spots.push({ id, x: column + ASIDE[k % ASIDE.length], y: row.get(id)! }));
  }

  // The unlinked topics, module by module in the order of the bands, a few to a column.
  const top = (bands.length > 0 ? bands[bands.length - 1].bottom : -GAP_ALONE) + GAP_ALONE;
  const alone = of.ids.filter((id) => !linked(of, id));
  const homes = [...new Set([...bands.map((band) => band.module), ...alone.map((id) => of.module[id])])]
    .map((module) => ({ module, ids: alone.filter((id) => of.module[id] === module) }))
    .filter((home) => home.ids.length > 0);
  const places = homes.reduce((sum, home) => sum + Math.ceil(home.ids.length / ALONE_ROWS), 0) + homes.length * 0.5;
  const pitch = columns / Math.max(1, places);
  const groups: Layout['alone']['groups'] = [];
  let x = pitch * 0.5;
  for (const { module, ids } of homes) {
    groups.push({ module, x, y: top });
    ids.forEach((id, k) => spots.push({ id, x: x + Math.floor(k / ALONE_ROWS) * pitch, y: top + (k % ALONE_ROWS) * ALONE_STEP }));
    x += (Math.ceil(ids.length / ALONE_ROWS) + 0.5) * pitch;
  }
  const bottom = alone.length > 0 ? top + (ALONE_ROWS - 1) * ALONE_STEP : top - GAP_ALONE;
  return { columns, rows: bottom, spots, bands, alone: { top, bottom, groups } };
}
