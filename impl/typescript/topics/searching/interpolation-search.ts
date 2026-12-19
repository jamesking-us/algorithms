// Interpolation search: guess where the target is from the values at the two ends.
import type { TracedArray, Tracer } from '#algoviz';

/** Return an index of target in the sorted array a, or -1 if it is absent. */
export function interpolationSearch(a: TracedArray, t: Tracer, target: number): number {
  t.set('target', target);
  let lo = 0;
  let hi = a.size() - 1;
  a.range('search', lo, hi);
  a.pointer('lo', lo);
  a.pointer('hi', hi);
  while (lo <= hi) {
    const low = a.get(lo);
    const high = a.get(hi);
    if (target < low || target > high) {
      break;
    }
    let probe: number;
    if (low === high) {
      probe = lo; // every value left equals the target; also avoids dividing by zero
    } else {
      probe = lo + Math.floor(((target - low) * (hi - lo)) / (high - low));
    }
    a.pointer('probe', probe);
    const value = a.get(probe);
    if (value === target) {
      a.mark(probe, 'path');
      return probe;
    }
    if (value < target) {
      lo = probe + 1;
      a.pointer('lo', lo);
    } else {
      hi = probe - 1;
      a.pointer('hi', hi);
    }
    a.range('search', lo, hi);
  }
  a.pointer('probe', -1);
  t.note('The target is outside the values that remain: it is not in the array');
  return -1;
}

export function run(input: { values: number[]; target: number }, t: Tracer): void {
  interpolationSearch(t.array('a', input.values), t, input.target);
}
