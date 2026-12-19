// Stooge sort: sort the first two thirds, then the last two thirds, then the first two thirds again.
import type { TracedArray, Tracer } from '#algoviz';

export function stoogeSort(a: TracedArray, t: Tracer): void {
  if (a.size() > 0) {
    sort(a, t, 0, a.size() - 1);
  }
  a.range('part', 0, -1);
  for (let i = 0; i < a.size(); i++) {
    a.mark(i, 'done');
  }
}

/** Sort a[lo..hi]. */
function sort(a: TracedArray, t: Tracer, lo: number, hi: number): void {
  t.enter('sort', { lo, hi });
  a.range('part', lo, hi);
  if (a.less(hi, lo)) {
    a.swap(lo, hi);
  }
  if (hi - lo + 1 > 2) {
    const third = Math.floor((hi - lo + 1) / 3);
    sort(a, t, lo, hi - third); // first two thirds
    sort(a, t, lo + third, hi); // last two thirds: the largest third is now in place
    sort(a, t, lo, hi - third); // first two thirds again
  }
  t.exit();
}

export function run(input: { values: number[] }, t: Tracer): void {
  stoogeSort(t.array('a', input.values), t);
}
