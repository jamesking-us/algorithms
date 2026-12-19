// Peak finding: binary search on the slope finds a value no smaller than its neighbours, in a row of values
// or, column by column, in a grid.
import type { GridSpec, TracedArray, TracedGrid, Tracer } from '#algoviz';

/** Return an index i with a[i] >= a[i - 1] and a[i] >= a[i + 1] (a missing neighbour counts as smaller). */
export function findPeak(a: TracedArray, t: Tracer): number {
  let lo = 0;
  let hi = a.size() - 1;
  a.range('search', lo, hi);
  while (lo < hi) {
    const mid = lo + Math.floor((hi - lo) / 2);
    a.pointer('mid', mid);
    if (a.less(mid, mid + 1)) {
      // Uphill to the right: walking right from mid must reach a peak before the end.
      t.note(`a[${mid}] < a[${mid + 1}]: the slope rises, so a peak lies to the right`);
      for (let i = lo; i < mid + 1; i++) {
        a.mark(i, 'rejected');
      }
      lo = mid + 1;
    } else {
      // Level or downhill: walking left from mid + 1 must reach a peak at or after lo.
      t.note(`a[${mid}] >= a[${mid + 1}]: the slope falls, so a peak lies at ${mid} or to its left`);
      for (let i = mid + 1; i < hi + 1; i++) {
        a.mark(i, 'rejected');
      }
      hi = mid;
    }
    a.range('search', lo, hi);
  }
  a.pointer('mid', -1);
  a.mark(lo, 'path');
  return lo;
}

/** Return [r, c] whose value is no smaller than the four cells around it. */
export function findPeak2d(m: TracedGrid, t: Tracer): [number, number] {
  let lo = 0;
  let hi = m.cols() - 1;
  while (true) {
    const mid = lo + Math.floor((hi - lo) / 2);
    t.set('column', mid);
    // The largest value in the middle column is no smaller than anything above or below it.
    let best = 0;
    let top = m.get(0, mid);
    for (let r = 1; r < m.rows(); r++) {
      const value = m.get(r, mid);
      if (value > top) {
        best = r;
        top = value;
      }
    }
    m.mark(best, mid, 'active');
    const left = mid > 0 ? m.get(best, mid - 1) : top;
    if (left > top) {
      t.note(`${left} on the left beats the column's largest, ${top}: a peak lies in the columns to the left`);
      for (let c = mid; c < hi + 1; c++) {
        for (let r = 0; r < m.rows(); r++) {
          m.mark(r, c, 'rejected');
        }
      }
      hi = mid - 1;
      continue;
    }
    const right = mid < m.cols() - 1 ? m.get(best, mid + 1) : top;
    if (right > top) {
      t.note(`${right} on the right beats the column's largest, ${top}: a peak lies in the columns to the right`);
      for (let c = lo; c < mid + 1; c++) {
        for (let r = 0; r < m.rows(); r++) {
          m.mark(r, c, 'rejected');
        }
      }
      lo = mid + 1;
      continue;
    }
    t.note(`${top} is the largest in its column and no smaller than its left and right neighbours: a peak`);
    m.mark(best, mid, 'path');
    return [best, mid];
  }
}

export function run(input: { values?: number[]; heights?: GridSpec }, t: Tracer): void {
  if (input.values !== undefined) {
    findPeak(t.array('a', input.values), t);
  } else {
    findPeak2d(t.grid('heights', input.heights!), t);
  }
}
