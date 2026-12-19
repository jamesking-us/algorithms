// Binary search: halve a sorted range until the target is found or nothing is left.
import type { TracedArray, Tracer } from '#algoviz';

/** Return an index of target in the sorted array a, or -1 if it is absent. */
export function binarySearch(a: TracedArray, t: Tracer, target: number): number {
  t.set('target', target);
  let lo = 0;
  let hi = a.size() - 1;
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
  binarySearch(t.array('a', input.values), t, input.target);
}
