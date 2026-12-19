// Quicksort with three-way partitioning (first element as pivot).
import type { TracedArray, Tracer } from '#algoviz';

export function threeWayQuicksort(a: TracedArray, t: Tracer): void {
  sort(a, t, 0, a.size() - 1);
  a.range('subarray', 0, -1);
}

function sort(a: TracedArray, t: Tracer, lo: number, hi: number): void {
  t.enter('sort', { lo, hi });
  a.range('subarray', lo, hi);
  if (lo < hi) {
    // The pivot is the value that starts at a[lo]. Throughout the loop:
    //   a[lo..lt-1] < pivot,  a[lt..i-1] == pivot,  a[i..gt] not examined yet,  a[gt+1..hi] > pivot.
    let lt = lo;
    let i = lo + 1;
    let gt = hi;
    a.range('pivot block', lt, i - 1);
    while (i <= gt) {
      if (a.less(i, lt)) { // smaller: swap it in front of the pivot block
        a.swap(lt, i);
        lt++;
        i++;
        a.range('pivot block', lt, i - 1);
      } else if (a.less(lt, i)) { // larger: swap it to the far end
        a.swap(i, gt);
        gt--;
      } else { // equal: the pivot block grows
        i++;
        a.range('pivot block', lt, i - 1);
      }
    }
    for (let k = lt; k <= gt; k++) {
      a.mark(k, 'done');
    }
    a.range('pivot block', 0, -1);
    sort(a, t, lo, lt - 1);
    sort(a, t, gt + 1, hi);
  } else if (lo === hi) {
    a.mark(lo, 'done');
  }
  t.exit();
}

export function run(input: { values: number[] }, t: Tracer): void {
  threeWayQuicksort(t.array('a', input.values), t);
}
