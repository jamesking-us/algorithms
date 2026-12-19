// Exponential search: double a bound until it reaches the target, then binary search.
import type { TracedArray, Tracer } from '#algoviz';

/** Return an index of target in the sorted array a, or -1 if it is absent. */
export function exponentialSearch(a: TracedArray, t: Tracer, target: number): number {
  t.set('target', target);
  const n = a.size();
  let bound = 1;
  a.pointer('bound', bound);
  while (bound < n && a.get(bound) < target) {
    bound *= 2;
    a.pointer('bound', bound);
  }
  a.pointer('bound', -1);
  return binarySearch(a, t, target, Math.floor(bound / 2), Math.min(bound, n - 1));
}

/** Return an index of target within a[lo .. hi], or -1 if it is absent. */
function binarySearch(a: TracedArray, t: Tracer, target: number, lo: number, hi: number): number {
  a.range('search', lo, hi);
  a.pointer('lo', lo);
  a.pointer('hi', hi);
  while (lo <= hi) {
    const mid = lo + Math.floor((hi - lo) / 2);
    a.pointer('mid', mid);
    const value = a.get(mid);
    if (value === target) {
      a.mark(mid, 'path');
      return mid;
    }
    if (value < target) {
      lo = mid + 1;
      a.pointer('lo', lo);
    } else {
      hi = mid - 1;
      a.pointer('hi', hi);
    }
    a.range('search', lo, hi);
  }
  a.pointer('mid', -1);
  t.note('The search range is empty: the target is not in the array');
  return -1;
}

export function run(input: { values: number[]; target: number }, t: Tracer): void {
  exponentialSearch(t.array('a', input.values), t, input.target);
}
