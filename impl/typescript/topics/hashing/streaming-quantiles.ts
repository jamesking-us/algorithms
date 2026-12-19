// Streaming quantiles with a KLL-style sketch: compactors of k items stacked in levels. Level h
// holds items that each stand for 2^h items of the stream. When a level is full it is sorted, every
// other item is kept, from a random first position, and the kept items move up a level with double
// the weight. The median or the 99th percentile is then read off the weighted items in order.
//
// Every compaction at level h moves any rank by at most 2^h, so the sum of those weights is a
// bound on the rank error that holds for every stream; the random offsets make most errors cancel.
import { Prng, type TracedPlane, type Tracer } from '#algoviz';

/** A stored item: its value and its point on the plane. */
type Item = [value: number, point: number];

/** A stored item with its weight, for answering queries. */
type Weighted = [value: number, weight: number, point: number];

/** Levels of at most k items; an item at level h weighs 2^h. k is even. */
class Sketch {
  private readonly k: number;
  private readonly plane: TracedPlane;
  private readonly prng: Prng;
  private readonly randomOffsets: boolean;
  private readonly t: Tracer;
  levels: Item[][] = [[]]; // each item: (value, point on the plane)
  bound = 0; // the most any rank can be off by: the weight of every compaction so far

  constructor(k: number, plane: TracedPlane, prng: Prng, randomOffsets: boolean, t: Tracer) {
    this.k = k;
    this.plane = plane;
    this.prng = prng;
    this.randomOffsets = randomOffsets;
    this.t = t;
  }

  size(): number {
    let count = 0;
    for (const level of this.levels) {
      count += level.length;
    }
    return count;
  }

  insert(value: number): void {
    this.levels[0].push([value, this.plane.add(value, 0.0)]);
    let h = 0;
    while (this.levels[h].length >= this.k) {
      this.compact(h);
      h += 1;
    }
  }

  /** Sort a full level, keep every other item from a random start and move those up a level. */
  compact(h: number): void {
    const items = [...this.levels[h]].sort((a, b) => a[0] - b[0] || a[1] - b[1]); // by value, ties by point: the same order in every language
    const offset = this.randomOffsets ? this.prng.nextInt(2) : 0;
    const kept: Item[] = [];
    const dropped: number[] = [];
    for (let i = offset; i < items.length; i += 2) {
      kept.push(items[i]);
    }
    for (let i = 1 - offset; i < items.length; i += 2) {
      dropped.push(items[i][1]);
    }
    this.t.set('compaction', `level ${h}: keep positions ${offset}, ${offset + 2}, ${offset + 4}, ...`);
    this.plane.markAll(dropped, 'rejected');
    this.plane.removeAll(dropped);
    if (h + 1 === this.levels.length) {
      this.levels.push([]);
    }
    for (const [value, point] of kept) {
      this.plane.move(point, value, h + 1.0);
    }
    this.levels[h] = [];
    this.levels[h + 1].push(...kept);
    this.bound += 2 ** h;
    this.t.set('rank error bound', this.bound);
  }

  /** Every stored item as (value, weight, point), in order of value; ties by level, then point. */
  weighted(): Weighted[] {
    const items: [number, number, number][] = [];
    for (let h = 0; h < this.levels.length; h++) {
      for (const [value, point] of this.levels[h]) {
        items.push([value, h, point]);
      }
    }
    items.sort((a, b) => a[0] - b[0] || a[1] - b[1] || a[2] - b[2]);
    return items.map(([value, h, point]) => [value, 2 ** h, point]);
  }

  /** The estimated number of stream items at or below the value. */
  rank(value: number): number {
    let total = 0;
    for (const [v, weight] of this.weighted()) {
      if (v <= value) {
        total += weight;
      }
    }
    return total;
  }

  /** The first stored item whose weighted rank reaches percent% of n, and its point. */
  quantile(percent: number, n: number): [number, number] {
    let total = 0;
    for (const [value, weight, point] of this.weighted()) {
      total += weight;
      if (total * 100 >= percent * n) {
        return [value, point];
      }
    }
    throw new Error('the weights add up to less than n');
  }
}

/** The highest level n items can reach: level h appears once k items of weight 2^(h-1) have been seen. */
function topLevel(k: number, n: number): number {
  let h = 0;
  while (k * 2 ** h <= n) {
    h += 1;
  }
  return h;
}

interface Input {
  k: number;
  stream: number[];
  seed: number;
  random_offsets: boolean;
  queries: number[];
}

export function run(input: Input, t: Tracer): void {
  const k = input.k;
  const stream = input.stream;
  const n = stream.length;
  t.legend('rejected', 'Discarded');
  t.legend('path', 'Sketch answer');
  t.legend('target', 'Exact answer');
  const levels = topLevel(k, n);
  const plane = t.plane('sketch', {
    x_min: 0, x_max: 1000, y_min: -0.5, y_max: levels + 0.5,
    x_label: 'value', y_label: 'level',
  });
  const memory = t.plot('memory', ['stream', 'sketch'], 'items seen', 'items stored', { steps: ['sketch'] });
  const sketch = new Sketch(k, plane, new Prng(input.seed), input.random_offsets, t);
  const seen: number[] = []; // the whole stream, which the sketch exists to avoid keeping: for comparison only
  for (const value of stream) {
    sketch.insert(value);
    seen.push(value);
    memory.add('stream', seen.length, seen.length);
    memory.add('sketch', seen.length, sketch.size());
  }

  const ordered = [...seen].sort((a, b) => a - b);
  for (const percent of input.queries) {
    const [value, point] = sketch.quantile(percent, n);
    const exact = ordered[Math.floor((percent * n + 99) / 100) - 1];
    plane.path('sketch answer', [[value, -0.5], [value, levels + 0.5]], false, 'path');
    plane.path('exact answer', [[exact, -0.5], [exact, levels + 0.5]], false, 'target');
    plane.probe(point);
    const estimated = sketch.rank(value);
    let trueRank = 0;
    for (const v of seen) {
      if (v <= value) {
        trueRank += 1;
      }
    }
    t.note(`p${percent}: the sketch says ${value}, exactly it is ${exact}. Rank of ${value}: `
      + `${estimated} in the sketch, ${trueRank} in the stream, off by ${Math.abs(estimated - trueRank)} `
      + `(bound ${sketch.bound})`);
  }
  t.note(`${n} items seen, ${sketch.size()} stored`);
}
