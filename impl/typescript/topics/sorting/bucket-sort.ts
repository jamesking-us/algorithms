// Bucket sort: scatter the values into buckets that each cover part of the range, then sort each bucket.
import type { TracedArray, Tracer } from '#algoviz';

/** Sort a, whose values must all be integers in 0..limit-1, using `count` buckets of equal width. */
export function bucketSort(a: TracedArray, t: Tracer, count: number, limit: number): void {
  const n = a.size();
  const buckets = t.buckets('buckets', count);

  t.note('Scatter: each value goes into the bucket that covers its part of the range');
  for (let i = 0; i < n; i++) {
    const v = a.get(i);
    const b = Math.floor((v * count) / limit);
    t.set('bucket', `floor(${v} * ${count} / ${limit}) = ${b}`);
    buckets.put(b, v);
  }

  t.note("Gather: empty the buckets in order into the array, and sort each one's stretch by insertion");
  let start = 0; // where the current bucket's values begin in the array
  for (let b = 0; b < count; b++) {
    const size = buckets.size(b);
    if (size === 0) {
      continue;
    }
    const end = start + size - 1;
    a.range('bucket', start, end);
    for (let i = start; i <= end; i++) {
      const v = buckets.peekKey(b, 0);
      buckets.remove(b, 0);
      a.set(i, v);
    }
    insertionSort(a, start, end);
    for (let i = start; i <= end; i++) {
      a.mark(i, 'done');
    }
    start = end + 1;
  }
  if (n > 0) {
    a.range('bucket', 0, -1);
  }
}

/** Sort a[lo..hi]: let each value in turn sink leftwards past the larger ones before it. */
function insertionSort(a: TracedArray, lo: number, hi: number): void {
  for (let i = lo + 1; i <= hi; i++) {
    let j = i;
    while (j > lo && a.less(j, j - 1)) {
      a.swap(j, j - 1);
      j--;
    }
  }
}

interface Input {
  values: number[];
  buckets: number;
  limit: number;
}

export function run(input: Input, t: Tracer): void {
  bucketSort(t.array('a', input.values), t, input.buckets, input.limit);
}
