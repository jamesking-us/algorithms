// Ternary search: find the peak of values that rise and then fall.
import type { TracedArray, Tracer } from '#algoviz';

/**
 * Return the index of the maximum of a unimodal array.
 *
 * The values must strictly increase up to the maximum and strictly decrease after it
 * (either side may be empty). Requires a.size() >= 1.
 */
export function ternarySearch(a: TracedArray): number {
  let lo = 0;
  let hi = a.size() - 1;
  a.range('search', lo, hi);
  while (lo < hi) {
    const third = Math.floor((hi - lo) / 3);
    const m1 = lo + third;
    const m2 = hi - third;
    a.pointer('m1', m1);
    a.pointer('m2', m2);
    if (a.less(m1, m2)) {
      lo = m1 + 1; // still rising at m1: the peak is to its right
    } else {
      hi = m2 - 1; // already falling at m2: the peak is to its left
    }
    a.range('search', lo, hi);
  }
  a.pointer('m1', -1);
  a.pointer('m2', -1);
  a.mark(lo, 'path');
  return lo;
}

export function run(input: { values: number[] }, t: Tracer): void {
  ternarySearch(t.array('a', input.values));
}
