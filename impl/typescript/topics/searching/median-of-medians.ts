// Median of medians: selection in linear time in the worst case, by choosing a pivot that cannot be bad.
import type { TracedArray, Tracer } from '#algoviz';

/**
 * Return the k-th smallest value, counting from k = 0 for the minimum.
 *
 * Rearranges a so that the answer is at index k. Requires 0 <= k < a.size().
 */
export function medianOfMedians(a: TracedArray, t: Tracer, k: number): number {
  t.set('k', k);
  a.pointer('k', k);
  select(a, t, 0, a.size() - 1, k);
  a.range('search', k, k);
  const answer = a.get(k);
  a.mark(k, 'path');
  return answer;
}

/** Rearrange a[lo..hi] so that a[k] holds the value that sorting the range would put there. */
function select(a: TracedArray, t: Tracer, lo: number, hi: number, k: number): void {
  t.enter('select', { lo, hi, k });
  a.range('search', lo, hi);
  if (hi - lo < 5) {
    insertionSort(a, lo, hi);
  } else {
    const pivot = medianOfGroupMedians(a, t, lo, hi);
    a.range('search', lo, hi);
    const [lt, gt] = partition(a, lo, hi, pivot);
    t.note(`Pivot ${a.peek(lt)}: ${lt - lo} of the ${hi - lo + 1} values are smaller and ${hi - gt} are larger`);
    if (k < lt) {
      select(a, t, lo, lt - 1, k);
    } else if (k > gt) {
      select(a, t, gt + 1, hi, k);
    }
  }
  t.exit();
}

/** Find a pivot for a[lo..hi] that is certain to be near the middle; return its index. */
function medianOfGroupMedians(a: TracedArray, t: Tracer, lo: number, hi: number): number {
  // Sort each group of five (the last may be shorter): its median is then its middle value.
  for (let start = lo; start <= hi; start += 5) {
    const end = Math.min(start + 4, hi);
    a.range('group', start, end);
    insertionSort(a, start, end);
    a.mark(Math.floor((start + end) / 2), 'active');
  }
  a.range('group', 0, -1);
  // Gather the medians at the front of the range.
  let count = 0;
  for (let start = lo; start <= hi; start += 5) {
    const median = Math.floor((start + Math.min(start + 4, hi)) / 2);
    a.mark(median, 'idle');
    a.swap(lo + count, median);
    count++;
  }
  a.range('row of medians', lo, lo + count - 1);
  // Their median is found by this same algorithm, on a fifth as many values.
  const middle = lo + Math.floor((count - 1) / 2);
  select(a, t, lo, lo + count - 1, middle);
  if (count > 5) { // that call partitioned: its marks are true of the medians, not of this range
    for (let i = lo; i < lo + count; i++) {
      a.mark(i, 'idle');
    }
  }
  a.range('row of medians', 0, -1);
  return middle;
}

/**
 * Split a[lo..hi] three ways around the value at index pivot.
 *
 * Returns [lt, gt]: a[lo..lt-1] is smaller than the pivot, a[lt..gt] equals it, a[gt+1..hi] is larger.
 */
function partition(a: TracedArray, lo: number, hi: number, pivot: number): [number, number] {
  a.swap(pivot, hi); // park the pivot at the end while the others are split
  a.mark(hi, 'pivot');
  // Throughout the loop:
  //   a[lo..lt-1] < pivot,  a[lt..i-1] == pivot,  a[i..gt] not examined yet,  a[gt+1..hi-1] > pivot.
  let lt = lo;
  let i = lo;
  let gt = hi - 1;
  while (i <= gt) {
    if (a.less(i, hi)) {
      a.swap(lt, i);
      lt++;
      i++;
    } else if (a.less(hi, i)) {
      a.swap(i, gt);
      gt--;
    } else {
      i++;
    }
  }
  gt++;
  a.swap(gt, hi); // the pivot joins the values equal to it
  a.mark(hi, 'idle');
  for (let j = lt; j <= gt; j++) {
    a.mark(j, 'done');
  }
  return [lt, gt];
}

/** Sort a[lo..hi], at most five values. */
function insertionSort(a: TracedArray, lo: number, hi: number): void {
  for (let i = lo + 1; i <= hi; i++) {
    let j = i;
    while (j > lo && a.less(j, j - 1)) {
      a.swap(j - 1, j);
      j--;
    }
  }
}

export function run(input: { values: number[]; k: number }, t: Tracer): void {
  medianOfMedians(t.array('a', input.values), t, input.k);
}
