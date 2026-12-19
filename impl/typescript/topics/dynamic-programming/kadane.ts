// Kadane's algorithm: the contiguous run of values with the largest sum, in one pass.
import type { TracedArray, Tracer } from '#algoviz';

/** Return [lo, hi, total]: a[lo..hi] has the largest sum of any non-empty run in a. */
export function maxSubarray(a: TracedArray, t: Tracer): [number, number, number] {
  a.pointer('i', 0);
  let current = a.get(0); // the largest sum of a run that ends exactly at i
  let start = 0; // where that run begins
  a.pointer('start', start);
  t.set('current sum', current);
  let best = current;
  let lo = 0;
  let hi = 0;
  a.range('best window', lo, hi);
  t.set('best sum', best);

  for (let i = 1; i < a.size(); i++) {
    a.pointer('i', i);
    const x = a.get(i);
    if (current < 0) {
      current = x; // a run that sums to less than nothing is not worth extending
      start = i;
      a.pointer('start', start);
    } else {
      current += x;
    }
    t.set('current sum', current);
    if (current > best) {
      best = current;
      lo = start;
      hi = i;
      a.range('best window', lo, hi);
      t.set('best sum', best);
    }
  }
  return [lo, hi, best];
}

export function run(input: { values: number[] }, t: Tracer): void {
  maxSubarray(t.array('a', input.values), t);
}
