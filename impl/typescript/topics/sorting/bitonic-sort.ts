// Bitonic sort: a sorting network. It compares the same pairs of positions in the same order whatever the values are.
import type { TracedArray, Tracer } from '#algoviz';

/** Sort a, whose length must be a power of two. */
export function bitonicSort(a: TracedArray, t: Tracer): void {
  const n = a.size();
  let stages = 0; // log2(n)
  while (2 << stages <= n) {
    stages++;
  }
  t.set('comparators', Math.floor((n * stages * (stages + 1)) / 4)); // the size of the network: it depends on n alone
  let size = 2;
  for (let stage = 1; stage <= stages; stage++) {
    if (size < n) {
      t.note(`Stage ${stage}: merge bitonic sequences of length ${size}, into rising and falling order in turn`);
    } else {
      t.note(`Stage ${stage}: merge the bitonic sequence of length ${size} into rising order`);
    }
    for (let lo = 0; lo < n; lo += size) {
      // Neighbouring blocks are sorted in opposite directions, so that together they rise and
      // then fall: a bitonic sequence for the next stage. The last stage has one block, rising.
      bitonicMerge(a, lo, size, Math.floor(lo / size) % 2 === 0);
    }
    size *= 2;
  }
  if (n > 1) {
    a.range('bitonic sequence', 0, -1);
  }
  for (let i = 0; i < n; i++) {
    a.mark(i, 'done');
  }
}

/** Sort a[lo..lo+size-1], which rises and then falls (or falls and then rises), into the given order. */
function bitonicMerge(a: TracedArray, lo: number, size: number, rising: boolean): void {
  a.range('bitonic sequence', lo, lo + size - 1);
  let half = Math.floor(size / 2);
  while (half >= 1) {
    // Compare each value with the one `half` further on. Afterwards each stretch of `half` values is
    // bitonic again, and no value is on the wrong side of the boundary between two stretches.
    for (let start = lo; start < lo + size; start += 2 * half) {
      for (let i = start; i < start + half; i++) {
        compareExchange(a, i, i + half, rising);
      }
    }
    half = Math.floor(half / 2);
  }
}

/** One comparator, for i < j: put the smaller of a[i] and a[j] first if rising, the larger first if not. */
function compareExchange(a: TracedArray, i: number, j: number, rising: boolean): void {
  if (rising) {
    if (a.less(j, i)) {
      a.swap(i, j);
    }
  } else {
    if (a.less(i, j)) {
      a.swap(i, j);
    }
  }
}

export function run(input: { values: number[] }, t: Tracer): void {
  bitonicSort(t.array('a', input.values), t);
}
