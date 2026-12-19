// Introsort: quicksort that counts how deep it has gone and hands a range to heapsort when that is too deep.
import type { TracedArray, Tracer } from '#algoviz';

const SMALL = 5; // a range shorter than this is finished by insertion sort; libraries use 16 to 32

export function introsort(a: TracedArray, t: Tracer): void {
  const n = a.size();
  const limit = 2 * floorLog2(n); // balanced quicksort needs about log2(n) levels; twice that means it is going badly
  t.set('depth limit', limit);
  sort(a, t, 0, n - 1, 0, limit);
  a.range('subarray', 0, -1);
}

function sort(a: TracedArray, t: Tracer, lo: number, hi: number, depth: number, limit: number): void {
  t.enter('sort', { lo, hi, depth });
  a.range('subarray', lo, hi);
  if (hi - lo + 1 < SMALL) {
    insertionSort(a, lo, hi);
  } else if (depth === limit) {
    t.note(`Depth ${depth} is the limit: quicksort stops here and heapsort finishes positions ${lo} to ${hi}`);
    heapsort(a, lo, hi);
  } else {
    const p = partition(a, lo, hi);
    sort(a, t, lo, p - 1, depth + 1, limit);
    sort(a, t, p + 1, hi, depth + 1, limit);
  }
  t.exit();
}

/** Partition a[lo..hi] around the median of its first, middle and last values; return the pivot's index. */
function partition(a: TracedArray, lo: number, hi: number): number {
  const mid = Math.floor((lo + hi) / 2);
  // Put the three samples in order. Then a[lo] and a[hi] are already on the correct sides of the pivot, a[mid].
  if (a.less(mid, lo)) {
    a.swap(lo, mid);
  }
  if (a.less(hi, lo)) {
    a.swap(lo, hi);
  }
  if (a.less(hi, mid)) {
    a.swap(mid, hi);
  }
  a.swap(mid, hi - 1); // park the pivot beside the last value while the rest is partitioned
  a.mark(hi - 1, 'pivot');
  let i = lo + 1;
  for (let j = lo + 1; j < hi - 1; j++) {
    if (a.less(j, hi - 1)) {
      a.swap(i, j);
      i++;
    }
  }
  a.mark(hi - 1, 'idle');
  a.swap(i, hi - 1);
  a.mark(i, 'done');
  return i;
}

/** Sort a[lo..hi]: let each value in turn sink leftwards past the larger ones before it. */
function insertionSort(a: TracedArray, lo: number, hi: number): void {
  for (let i = lo + 1; i <= hi; i++) {
    let j = i;
    while (j > lo && a.less(j, j - 1)) {
      a.swap(j - 1, j);
      j--;
    }
  }
  for (let i = lo; i <= hi; i++) {
    a.mark(i, 'done');
  }
}

/** Sort a[lo..hi] in O(n log n) whatever its order: build a max-heap there, then move its largest to the end. */
function heapsort(a: TracedArray, lo: number, hi: number): void {
  const n = hi - lo + 1;
  a.range('heap', lo, hi);
  for (let i = Math.floor(n / 2) - 1; i >= 0; i--) {
    siftDown(a, lo, i, n);
  }
  for (let end = n - 1; end > 0; end--) {
    a.swap(lo, lo + end);
    a.mark(lo + end, 'done');
    a.range('heap', lo, lo + end - 1);
    siftDown(a, lo, 0, end);
  }
  a.range('heap', 0, -1);
  a.mark(lo, 'done');
}

/** Let the heap's value i sink until neither child is larger. The heap is a[lo..lo+n-1], with its root at lo. */
function siftDown(a: TracedArray, lo: number, i: number, n: number): void {
  while (2 * i + 1 < n) {
    let child = 2 * i + 1;
    if (child + 1 < n && a.less(lo + child, lo + child + 1)) {
      child++; // the larger of the two children
    }
    if (!a.less(lo + i, lo + child)) {
      break;
    }
    a.swap(lo + i, lo + child);
    i = child;
  }
}

/** The largest k with 2^k <= n, and 0 when n is 0. */
function floorLog2(n: number): number {
  let k = 0;
  while (n > 1) {
    n = Math.floor(n / 2);
    k++;
  }
  return k;
}

export function run(input: { values: number[] }, t: Tracer): void {
  introsort(t.array('a', input.values), t);
}
