// Prefix sums answer range-sum queries in O(1); difference arrays apply range updates in O(1).
import type { GridSpec, TracedArray, TracedGrid, Tracer } from '#algoviz';

/** prefix[i] becomes values[0] + ... + values[i-1]; prefix[0] is 0. */
function buildPrefix(values: TracedArray, prefix: TracedArray): void {
  prefix.set(0, 0);
  for (let i = 0; i < values.size(); i++) {
    const value = values.get(i);
    const before = prefix.get(i);
    prefix.set(i + 1, before + value);
  }
}

/** values[lo] + ... + values[hi], from two entries of the prefix array. */
function rangeSum(values: TracedArray, prefix: TracedArray, t: Tracer, lo: number, hi: number): number {
  values.range('query', lo, hi);
  prefix.pointer('hi + 1', hi + 1);
  prefix.pointer('lo', lo);
  const uptoHi = prefix.get(hi + 1);
  const beforeLo = prefix.get(lo);
  const total = uptoHi - beforeLo;
  t.set('sum', total);
  return total;
}

/** Add delta to values[lo .. hi] for each update [lo, hi, delta], at O(1) per update. */
function applyUpdates(values: TracedArray, t: Tracer, updates: number[][]): void {
  const n = values.size();
  const diff = t.array('difference', new Array<number>(n + 1).fill(0));
  // diff[i] = values[i] - values[i-1]: the values are the prefix sums of diff.
  let previous = 0;
  for (let i = 0; i < n; i++) {
    const value = values.get(i);
    diff.set(i, value - previous);
    previous = value;
  }
  for (const [lo, hi, delta] of updates) {
    t.set('delta', delta);
    values.range('update', lo, hi);
    const start = diff.get(lo);
    diff.set(lo, start + delta); // from lo on, everything rises by delta
    const stop = diff.get(hi + 1);
    diff.set(hi + 1, stop - delta); // and from hi + 1 on it falls back
  }
  values.range('update', 1, 0);
  // One pass of prefix sums turns the differences back into values.
  let running = 0;
  for (let i = 0; i < n; i++) {
    const step = diff.get(i);
    running += step;
    values.set(i, running);
  }
}

/** prefix[r][c] becomes the sum of the table's top-left r rows by c columns. */
function buildPrefix2d(table: TracedGrid, prefix: TracedGrid): void {
  for (let r = 0; r < table.rows() + 1; r++) {
    prefix.set(r, 0, 0);
  }
  for (let c = 1; c < table.cols() + 1; c++) {
    prefix.set(0, c, 0);
  }
  for (let r = 1; r < table.rows() + 1; r++) {
    for (let c = 1; c < table.cols() + 1; c++) {
      const cell = table.get(r - 1, c - 1);
      const above = prefix.get(r - 1, c);
      const left = prefix.get(r, c - 1);
      const corner = prefix.get(r - 1, c - 1); // counted twice, in above and in left
      prefix.set(r, c, cell + above + left - corner);
    }
  }
}

/** The sum of table[r1 .. r2][c1 .. c2], from four corners of the prefix table. */
function rectangleSum(table: TracedGrid, prefix: TracedGrid, t: Tracer, query: number[]): number {
  const [r1, c1, r2, c2] = query;
  for (let r = r1; r < r2 + 1; r++) {
    for (let c = c1; c < c2 + 1; c++) {
      table.mark(r, c, 'frontier');
    }
  }
  const whole = prefix.get(r2 + 1, c2 + 1);
  prefix.mark(r2 + 1, c2 + 1, 'path');
  const above = prefix.get(r1, c2 + 1);
  prefix.mark(r1, c2 + 1, 'rejected');
  const left = prefix.get(r2 + 1, c1);
  prefix.mark(r2 + 1, c1, 'rejected');
  const corner = prefix.get(r1, c1);
  prefix.mark(r1, c1, 'path'); // subtracted twice, so added back once
  const total = whole - above - left + corner;
  t.set('sum', total);
  return total;
}

function clearRectangle(table: TracedGrid, prefix: TracedGrid, query: number[]): void {
  const [r1, c1, r2, c2] = query;
  for (let r = r1; r < r2 + 1; r++) {
    for (let c = c1; c < c2 + 1; c++) {
      table.mark(r, c, 'idle');
    }
  }
  prefix.mark(r2 + 1, c2 + 1, 'idle');
  prefix.mark(r1, c2 + 1, 'idle');
  prefix.mark(r2 + 1, c1, 'idle');
  prefix.mark(r1, c1, 'idle');
}

function numbered(count: number): string[] {
  return Array.from({ length: count }, (_, i) => String(i));
}

interface Input {
  values?: number[];
  queries?: number[][];
  updates?: number[][];
  table?: GridSpec;
  rectangles?: number[][];
}

export function run(input: Input, t: Tracer): void {
  if (input.values !== undefined) {
    const values = t.array('values', input.values);
    const queries = input.queries!;
    if (queries.length > 0) {
      const prefix = t.array('prefix', new Array<number>(values.size() + 1).fill(0));
      buildPrefix(values, prefix);
      for (const [lo, hi] of queries) {
        rangeSum(values, prefix, t, lo, hi);
      }
      values.range('query', 1, 0);
    }
    const updates = input.updates!;
    if (updates.length > 0) {
      applyUpdates(values, t, updates);
    }
  }
  if (input.table !== undefined) {
    const table = t.grid('table', input.table);
    const prefixTable = t.table('prefix', numbered(table.rows() + 1), numbered(table.cols() + 1));
    buildPrefix2d(table, prefixTable);
    const rectangles = input.rectangles!;
    rectangles.forEach((query, i) => {
      if (i > 0) {
        clearRectangle(table, prefixTable, rectangles[i - 1]);
      }
      rectangleSum(table, prefixTable, t, query);
    });
  }
}
