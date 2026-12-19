// Top-down merge sort with one auxiliary array.
import type { TracedArray, Tracer } from '#algoviz';

export function mergeSort(a: TracedArray, t: Tracer): void {
  const aux = t.array('aux', a.toArray()); // scratch space: each merge overwrites the part it uses
  sort(a, aux, t, 0, a.size() - 1);
  a.range('subarray', 0, -1);
  aux.range('left run', 0, -1);
  aux.range('right run', 0, -1);
  if (a.size() === 1) {
    a.mark(0, 'done');
  }
}

function sort(a: TracedArray, aux: TracedArray, t: Tracer, lo: number, hi: number): void {
  t.enter('sort', { lo, hi });
  if (lo < hi) {
    const mid = Math.floor((lo + hi) / 2);
    sort(a, aux, t, lo, mid);
    sort(a, aux, t, mid + 1, hi);
    merge(a, aux, lo, mid, hi);
  }
  t.exit();
}

/** Merge the sorted runs a[lo..mid] and a[mid+1..hi] into one sorted run. */
function merge(a: TracedArray, aux: TracedArray, lo: number, mid: number, hi: number): void {
  const last = lo === 0 && hi === a.size() - 1; // the last merge puts every value in its final position
  a.range('subarray', lo, hi);
  aux.range('left run', lo, mid);
  aux.range('right run', mid + 1, hi);
  for (let k = lo; k <= hi; k++) {
    aux.set(k, a.get(k));
  }
  let i = lo;
  let j = mid + 1;
  for (let k = lo; k <= hi; k++) {
    // Take from the right run only if its value is strictly smaller, so equal values keep their order.
    if (i > mid || (j <= hi && aux.less(j, i))) {
      a.set(k, aux.get(j));
      j++;
    } else {
      a.set(k, aux.get(i));
      i++;
    }
    if (last) {
      a.mark(k, 'done');
    }
  }
}

export function run(input: { values: number[] }, t: Tracer): void {
  mergeSort(t.array('a', input.values), t);
}
