// Fractional cascading: search several sorted lists for the same value with one binary search, then a
// constant amount of work per list, by copying every second value of each list into the list above.
import type { GraphSpec, TracedGraph, TracedGrid, Tracer } from '#algoviz';

/**
 * One augmented list: the native values of its own list merged with every second value of the level below.
 *
 * values[p] is the value at position p; native[p] says whether it came from this level's own list.
 * firstNative[p] is the index, in the level's own list, of the first native value at or after position p.
 * bridge[p] is the position in the level below of the first promoted copy at or after p (or the end).
 * Both have one more entry than values, for a search that runs off the end.
 */
class Level {
  readonly values: number[] = [];
  readonly native: boolean[] = [];
  readonly source: number[] = []; // where a promoted copy came from in the level below; -1 for natives
  readonly firstNative: number[] = [];
  readonly bridge: number[] = [];
  readonly natives: number;

  constructor(own: number[], below: Level | null) {
    const promoted: number[] = [];
    if (below !== null) {
      for (let p = 1; p < below.values.length; p += 2) {
        promoted.push(p);
      }
    }
    let i = 0;
    let j = 0;
    while (i < own.length || j < promoted.length) {
      if (j === promoted.length || (i < own.length && own[i] <= below!.values[promoted[j]])) {
        this.values.push(own[i]);
        this.native.push(true);
        this.source.push(-1);
        i += 1;
      } else {
        this.values.push(below!.values[promoted[j]]);
        this.native.push(false);
        this.source.push(promoted[j]);
        j += 1;
      }
    }
    const belowSize = below === null ? 0 : below.values.length;
    let natives = 0;
    let copies = 0;
    for (let p = 0; p < this.values.length + 1; p++) {
      this.firstNative.push(natives);
      this.bridge.push(Math.min(2 * copies + 1, belowSize));
      if (p < this.values.length) {
        if (this.native[p]) {
          natives += 1;
        } else {
          copies += 1;
        }
      }
    }
    this.natives = natives;
  }
}

/** The augmented lists, from the bottom up: the last list as it is, each one above merged with every
 * second value of the one below. */
function build(lists: number[][]): Level[] {
  const levels: Level[] = [];
  let below: Level | null = null;
  for (const own of [...lists].reverse()) {
    below = new Level(own, below);
    levels.push(below);
  }
  levels.reverse();
  return levels;
}

/** For each list, the index of its first value >= x (its length if there is none). */
function searchAll(
  levels: Level[],
  g: TracedGraph,
  first: number[],
  answers: TracedGrid,
  t: Tracer,
  query: number,
  x: number,
): number[] {
  t.set('x', x);
  const found: number[] = [];
  const nodes: [number, number][] = []; // [level, position] of every node whose mark changed, to put back afterwards
  const bridges: [number, number][] = []; // [level, position] of every bridge followed
  // One binary search, in the top augmented list only.
  const top = levels[0];
  let lo = 0;
  let hi = top.values.length;
  while (lo < hi) {
    const mid = lo + Math.floor((hi - lo) / 2);
    g.markNode(first[0] + mid, 'active');
    if (top.values[mid] < x) {
      lo = mid + 1;
    } else {
      hi = mid;
    }
    g.markNode(first[0] + mid, base(top, mid));
  }
  let p = lo;
  levels.forEach((level, k) => {
    if (k > 0) {
      // Follow the bridge down: the first value >= x in this level is at d or just before it.
      const above = levels[k - 1];
      const d = above.bridge[p];
      if (d < level.values.length) {
        const copy = bridgeFrom(above, p);
        g.markEdge(first[k - 1] + copy, first[k] + d, 'path');
        bridges.push([k - 1, copy]);
      }
      p = d;
      if (d > 0) {
        g.markNode(first[k] + d - 1, 'active');
        if (level.values[d - 1] >= x) {
          p = d - 1; // its mark changes again just below
        } else {
          g.markNode(first[k] + d - 1, base(level, d - 1));
        }
      }
    }
    const answer = level.firstNative[p];
    found.push(answer);
    const at = nativePosition(level, answer);
    if (p < level.values.length && p !== at) {
      g.markNode(first[k] + p, 'pivot');
      nodes.push([k, p]);
    }
    if (answer < level.natives) {
      g.markNode(first[k] + at, 'path');
      nodes.push([k, at]);
      answers.set(k, query, level.values[at]);
    } else {
      answers.setText(k, query, 'none');
    }
  });
  // Put the picture back for the next query.
  for (const [k, q] of bridges) {
    g.markEdge(first[k] + q, first[k + 1] + levels[k].source[q], 'tree');
  }
  for (const [k, q] of nodes) {
    g.markNode(first[k] + q, base(levels[k], q));
  }
  return found;
}

/** The mark a node has between queries: promoted copies stand out, native values do not. */
function base(level: Level, p: number): string {
  return level.native[p] ? 'idle' : 'frontier';
}

/** The position of the first promoted copy at or after p. */
function bridgeFrom(level: Level, p: number): number {
  while (level.native[p]) {
    p += 1;
  }
  return p;
}

/** The position in the augmented list of the native value with this index in the level's own list. */
function nativePosition(level: Level, index: number): number {
  for (let p = 0; p < level.values.length; p++) {
    if (level.native[p]) {
      if (index === 0) {
        return p;
      }
      index -= 1;
    }
  }
  return level.values.length;
}

/** Each augmented list as a row of nodes, top to bottom, joined left to right; each promoted copy joined
 * by a bridge to the value it copies in the row below. */
function graphSpec(levels: Level[]): GraphSpec {
  const widest = Math.max(...levels.map((level) => level.values.length));
  const nodes: GraphSpec['nodes'] = [];
  const edges: number[][] = [];
  let first = 0;
  levels.forEach((level, k) => {
    const size = level.values.length;
    for (let p = 0; p < size; p++) {
      const x = (p + 0.5 + (widest - size) / 2) / widest;
      const y = 0.1 + (0.8 * k) / Math.max(1, levels.length - 1);
      nodes.push({ label: String(level.values[p]), x, y });
      if (p > 0) {
        edges.push([first + p - 1, first + p, 1]);
      }
    }
    if (k > 0) {
      const aboveFirst = first - levels[k - 1].values.length;
      levels[k - 1].source.forEach((source, q) => {
        if (source >= 0) {
          edges.push([aboveFirst + q, first + source, 1]);
        }
      });
    }
    first += size;
  });
  return { directed: false, nodes, edges };
}

/** For each query x, the index in each list of its first value >= x. */
export function fractionalCascading(lists: number[][], queries: number[], t: Tracer): number[][] {
  const levels = build(lists);
  t.legend('frontier', 'Promoted copy');
  t.legend('tree', 'Bridge');
  t.legend('pivot', 'First value >= x');
  t.legend('path', 'Answer');
  const g = t.graph('lists', graphSpec(levels));
  const first: number[] = [];
  let total = 0;
  for (const level of levels) {
    first.push(total);
    total += level.values.length;
  }
  const answers = t.table(
    'answers',
    lists.map((_, k) => `list ${k + 1}`),
    queries.map((x) => `x = ${x}`),
  );
  // Show how the structure was built, bottom up.
  t.note(`Row ${levels.length} is list ${levels.length} as it is; each row above adds copies of every second value below it`);
  for (let k = levels.length - 2; k > -1; k--) {
    t.note(`Row ${k + 1}: list ${k + 1} merged with every second value of row ${k + 2}`);
    levels[k].source.forEach((source, q) => {
      if (source >= 0) {
        g.markNode(first[k] + q, 'frontier');
        g.markEdge(first[k] + q, first[k + 1] + source, 'tree');
      }
    });
  }
  const results: number[][] = [];
  queries.forEach((x, query) => {
    t.note(`Find the first value >= ${x} in every list: binary search the top row, then follow bridges down`);
    results.push(searchAll(levels, g, first, answers, t, query, x));
  });
  return results;
}

export function run(input: { lists: number[][]; queries: number[] }, t: Tracer): void {
  fractionalCascading(input.lists, input.queries, t);
}
