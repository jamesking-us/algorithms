// Quicksort with Lomuto partitioning (last element as pivot).
import type { TracedArray, Tracer } from '#algoviz';

export function quicksort(a: TracedArray, t: Tracer): void {
  sort(a, t, 0, a.size() - 1);
}

function sort(a: TracedArray, t: Tracer, lo: number, hi: number): void {
  t.enter('sort', { lo, hi });
  a.range('subarray', lo, hi);
  if (lo < hi) {
    const p = partition(a, lo, hi);
    sort(a, t, lo, p - 1);
    sort(a, t, p + 1, hi);
  } else if (lo === hi) {
    a.mark(lo, 'done');
  }
  t.exit();
}

/** Move everything smaller than the pivot to its left; return the pivot's index. */
function partition(a: TracedArray, lo: number, hi: number): number {
  a.mark(hi, 'pivot');
  let i = lo;
  for (let j = lo; j < hi; j++) {
    if (a.less(j, hi)) {
      a.swap(i, j);
      i++;
    }
  }
  a.swap(i, hi);
  a.mark(i, 'done');
  return i;
}

export function run(input: { values: number[] }, t: Tracer): void {
  quicksort(t.array('a', input.values), t);
}
