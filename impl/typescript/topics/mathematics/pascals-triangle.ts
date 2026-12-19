// Pascal's triangle: each row of binomial coefficients is built from the row above, every entry the sum of the two above it.
import type { TracedGrid, Tracer } from '#algoviz';

/**
 * Fill a table with rows 0 to rows - 1 of the triangle: row n, column k holds C(n, k), the ways to choose k of n.
 *
 * rows must be at most 32, so that every entry is below 2^31.
 */
function build(rows: number, t: Tracer): TracedGrid {
  const labels = Array.from({ length: rows }, (_, k) => String(k));
  const triangle = t.table('triangle', labels, labels);
  for (let n = 0; n < rows; n++) {
    triangle.set(n, 0, 1); // one way to choose nothing
    for (let k = 1; k < n; k++) {
      // Choose k of n: either the last item is left out (k of the n - 1 others) or it is taken (k - 1 of them).
      const left = triangle.get(n - 1, k - 1);
      const right = triangle.get(n - 1, k);
      triangle.set(n, k, left + right);
    }
    if (n > 0) {
      triangle.set(n, n, 1); // one way to choose everything
    }
  }
  return triangle;
}

/** Add up each row into a table beside the triangle: row n sums to 2^n. */
function rowSums(triangle: TracedGrid, t: Tracer): number[] {
  const rows = triangle.rows();
  const sums = t.table('row sums', Array.from({ length: rows }, (_, n) => String(n)), ['sum']);
  const totals: number[] = [];
  for (let n = 0; n < rows; n++) {
    let total = 0;
    for (let k = 0; k <= n; k++) {
      total += triangle.get(n, k);
    }
    sums.set(n, 0, total);
    totals.push(total);
  }
  t.note(`Every row sums to a power of two: row ${rows - 1} gives ${totals[totals.length - 1]}, the number of subsets of ${rows - 1} things`);
  return totals;
}

/** Add column `column` from its first entry down to row `last`; the total is the entry below and to the right. */
function hockeyStick(triangle: TracedGrid, column: number, last: number, t: Tracer): number {
  let total = 0;
  for (let n = column; n <= last; n++) {
    triangle.mark(n, column, 'path');
    total += triangle.get(n, column);
    t.set('total', total);
  }
  triangle.mark(last + 1, column + 1, 'target');
  const below = triangle.get(last + 1, column + 1);
  t.note(`C(${column}, ${column}) + … + C(${last}, ${column}) = ${total} = C(${last + 1}, ${column + 1}): the hockey stick`);
  return below;
}

/** Add the entries on each shallow diagonal, n + k = d, going up and to the right: the totals are Fibonacci numbers. */
function shallowDiagonals(triangle: TracedGrid, t: Tracer): number[] {
  const rows = triangle.rows();
  const sums = t.table('diagonal sums', Array.from({ length: rows }, (_, d) => String(d)), ['sum']);
  const totals: number[] = [];
  for (let d = 0; d < rows; d++) {
    let total = 0;
    for (let k = 0; k <= Math.floor(d / 2); k++) { // row d - k, column k: below the end of the row while k <= d - k
      triangle.mark(d - k, k, 'active');
      total += triangle.get(d - k, k);
    }
    sums.set(d, 0, total);
    totals.push(total);
    for (let k = 0; k <= Math.floor(d / 2); k++) {
      triangle.mark(d - k, k, 'idle');
    }
  }
  t.note(`Each diagonal sum is the sum of the two before it: ${totals.map((s) => String(s)).join(', ')}`);
  return totals;
}

/** Mark the odd entries. Taken modulo 2, the triangle draws Sierpiński's triangle. */
function oddEntries(triangle: TracedGrid, t: Tracer): number {
  let count = 0;
  for (let n = 0; n < triangle.rows(); n++) {
    for (let k = 0; k <= n; k++) {
      if (triangle.value(n, k) % 2 === 1) { // every entry was just written: look without reading it again
        triangle.mark(n, k, 'done');
        count += 1;
      }
    }
  }
  t.note(`${count} of the entries are odd: modulo 2, each row is the one above added to itself shifted by one`);
  return count;
}

interface Input {
  rows: number;
  show: string;
  column?: number;
  last?: number;
}

export function run(input: Input, t: Tracer): void {
  const triangle = build(input.rows, t);
  const show = input.show;
  if (show === 'row-sums') {
    rowSums(triangle, t);
  } else if (show === 'hockey-stick') {
    hockeyStick(triangle, input.column!, input.last!, t);
  } else if (show === 'diagonals') {
    shallowDiagonals(triangle, t);
  } else {
    oddEntries(triangle, t);
  }
}
