// Search in a rotated sorted array: binary search, deciding at each step which half is still in sorted order.
import type { TracedArray, Tracer } from '#algoviz';

/**
 * Return the index of target in a, or -1 if it is absent.
 *
 * a is a rising array of distinct values that has been rotated: some prefix was moved to the end.
 */
export function rotatedSearch(a: TracedArray, t: Tracer, target: number): number {
  t.set('target', target);
  let lo = 0;
  let hi = a.size() - 1;
  a.range('search', lo, hi);
  while (lo <= hi) {
    const oldLo = lo;
    const oldHi = hi;
    const mid = lo + Math.floor((hi - lo) / 2);
    a.pointer('mid', mid);
    const value = a.get(mid);
    if (value === target) {
      a.mark(mid, 'path');
      a.range('sorted half', 0, -1);
      return mid;
    }
    const first = a.get(lo);
    if (first <= value) {
      // a[lo..mid] rises: the break, if any, is to the right of mid.
      a.range('sorted half', lo, mid);
      if (first <= target && target < value) {
        t.note(`a[${lo}..${mid}] is sorted and ${first} <= ${target} < ${value}: keep the left half`);
        hi = mid - 1;
      } else {
        t.note(`a[${lo}..${mid}] is sorted but ${target} is not between ${first} and ${value}: keep the right half`);
        lo = mid + 1;
      }
    } else {
      // The break is in a[lo..mid], so a[mid..hi] rises.
      const last = a.get(hi);
      a.range('sorted half', mid, hi);
      if (value < target && target <= last) {
        t.note(`a[${mid}..${hi}] is sorted and ${value} < ${target} <= ${last}: keep the right half`);
        lo = mid + 1;
      } else {
        t.note(`a[${mid}..${hi}] is sorted but ${target} is not between ${value} and ${last}: keep the left half`);
        hi = mid - 1;
      }
    }
    for (let i = oldLo; i < oldHi + 1; i++) {
      if (i < lo || i > hi) {
        a.mark(i, 'rejected');
      }
    }
    a.range('search', lo, hi);
  }
  a.pointer('mid', -1);
  a.range('sorted half', 0, -1);
  t.note('The search range is empty: the target is not in the array');
  return -1;
}

export function run(input: { values: number[]; target: number }, t: Tracer): void {
  rotatedSearch(t.array('a', input.values), t, input.target);
}
