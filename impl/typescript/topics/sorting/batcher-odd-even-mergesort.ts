// Batcher's odd-even mergesort: a sorting network. Layer by layer it compares fixed pairs of positions,
// whatever the values are, merging sorted runs of length 1, 2, 4, ... into runs twice as long.
import type { TracedArray, Tracer } from '#algoviz';

/** Sort a, whose length must be a power of two. */
export function oddEvenMergesort(a: TracedArray, t: Tracer): void {
  const n = a.size();
  let stages = 0; // log2(n)
  while (2 << stages <= n) {
    stages++;
  }
  t.set('comparators', Math.floor(((stages * stages - stages + 4) << stages) / 4) - 1); // depends on n alone
  let width = 1;
  while (width < n) {
    // Merge neighbouring sorted runs of length `width` into sorted runs of length 2 * width.
    let gap = width;
    while (gap >= 1) {
      // One layer: every comparator joins positions `gap` apart, and no two share a position,
      // so a circuit could do them all at once.
      if (gap === width) {
        t.note(`Merge runs of ${width} into runs of ${2 * width}: first compare each value with the one ${gap} further on`);
      } else {
        t.note(`Next layer: compare values ${gap} apart; the first and last ${gap} of each run of ${2 * width} sit it out`);
      }
      let block = -1;
      let start = gap % width;
      while (start < n - gap) {
        for (let i = 0; i < Math.min(gap, n - start - gap); i++) {
          const lo = start + i;
          const hi = start + i + gap;
          if (Math.floor(lo / (2 * width)) === Math.floor(hi / (2 * width))) { // both inside the same pair of runs
            if (block !== Math.floor(lo / (2 * width))) {
              block = Math.floor(lo / (2 * width));
              a.range('merge', block * 2 * width, block * 2 * width + 2 * width - 1);
            }
            compareExchange(a, lo, hi);
          }
        }
        start += 2 * gap;
      }
      gap = Math.floor(gap / 2);
    }
    width *= 2;
  }
  if (n > 1) {
    a.range('merge', 0, -1);
  }
  for (let i = 0; i < n; i++) {
    a.mark(i, 'done');
  }
}

/** One comparator, for i < j: put the smaller of a[i] and a[j] first. */
function compareExchange(a: TracedArray, i: number, j: number): void {
  if (a.less(j, i)) {
    a.swap(i, j);
  }
}

export function run(input: { values: number[] }, t: Tracer): void {
  oddEvenMergesort(t.array('a', input.values), t);
}
