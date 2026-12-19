// Timsort: find the runs that are already in order, then merge them, keeping the stack of runs balanced.
import type { TracedArray, Tracer } from '#algoviz';

type Run = [number, number]; // where a run starts, and its length

/**
 * Sort a. Stable: equal values keep their order. Runs shorter than minRun are extended to it.
 *
 * CPython and Java choose minRun between 32 and 64 from the length of the array.
 */
export function timsort(a: TracedArray, t: Tracer, minRun: number): void {
  const n = a.size();
  const buffer = t.array('buffer', new Array<number>(n).fill(0)); // scratch space for merging, empty between merges
  buffer.extent(0, n);
  const runs: Run[] = []; // the stack: runs[0] is at the bottom and starts at index 0, each run starts where the one below ends
  let lo = 0;
  if (n > 0) {
    a.range('rest', 0, n - 1); // the part of the input that is not in a run yet
  }
  while (lo < n) {
    let length = countRun(a, t, lo);
    a.range(runName(runs.length), lo, lo + length - 1);
    const forced = Math.min(minRun, n - lo);
    if (length < forced) {
      t.note(`Only ${length} in order: extend the run to ${forced} values by insertion sort`);
      a.range(runName(runs.length), lo, lo + forced - 1);
      insertionSort(a, lo, lo + forced - 1, lo + length);
      length = forced;
    }
    runs.push([lo, length]);
    lo += length;
    a.range('rest', lo, n - 1);
    t.set('run lengths', lengths(runs));
    mergeCollapse(a, buffer, t, runs);
  }
  if (runs.length > 1) {
    t.note('The input is used up: merge the runs that are left, from the top of the stack down');
  }
  while (runs.length > 1) {
    let k = runs.length - 2;
    if (k > 0 && runs[k - 1][1] < runs[k + 1][1]) {
      k--;
    }
    mergeAt(a, buffer, t, runs, k);
  }
  if (n > 0) {
    a.range(runName(0), 0, -1);
  }
  for (let i = 0; i < n; i++) {
    a.mark(i, 'done');
  }
}

/** Length of the run that starts at lo. A strictly falling run is reversed, so every run ends up rising. */
function countRun(a: TracedArray, t: Tracer, lo: number): number {
  const n = a.size();
  let hi = lo + 1;
  if (hi === n) {
    return 1;
  }
  if (a.less(hi, lo)) {
    // Falling. It must fall strictly: reversing a run that held equal values would swap their order.
    while (hi + 1 < n && a.less(hi + 1, hi)) {
      hi++;
    }
    t.note(`Positions ${lo} to ${hi} fall strictly: reverse them to make a rising run`);
    let i = lo;
    let j = hi;
    while (i < j) {
      a.swap(i, j);
      i++;
      j--;
    }
  } else {
    while (hi + 1 < n && !a.less(hi + 1, hi)) {
      hi++;
    }
  }
  return hi - lo + 1;
}

/** Sort a[lo..hi], given that a[lo..start-1] is sorted already. (Real Timsort finds each place by binary search.) */
function insertionSort(a: TracedArray, lo: number, hi: number, start: number): void {
  for (let i = start; i <= hi; i++) {
    let j = i;
    while (j > lo && a.less(j, j - 1)) {
      a.swap(j - 1, j);
      j--;
    }
  }
}

/**
 * Merge until, reading down the stack, each run is longer than the one above it
 * and longer than the two above it together.
 */
function mergeCollapse(a: TracedArray, buffer: TracedArray, t: Tracer, runs: Run[]): void {
  while (runs.length > 1) {
    let k = runs.length - 2; // runs[k] and runs[k + 1] are the top two
    const x = runs[k][1];
    const y = runs[k + 1][1];
    let reason: string;
    if (k > 0 && runs[k - 1][1] <= x + y) {
      const w = runs[k - 1][1];
      reason = `Lengths ${w}, ${x}, ${y}: ${w} is not more than ${x} + ${y}`;
      if (w < y) {
        k--; // merge the middle run into the shorter of its neighbours
      }
    } else if (k > 1 && runs[k - 2][1] <= runs[k - 1][1] + x) {
      const v = runs[k - 2][1];
      const w = runs[k - 1][1];
      reason = `Lengths ${v}, ${w}, ${x}: ${v} is not more than ${w} + ${x}`;
      if (w < y) {
        k--;
      }
    } else if (x <= y) {
      reason = `Lengths ${x}, ${y}: ${x} is not more than ${y}`;
    } else {
      break;
    }
    t.note(`${reason}. Merge the ${runName(k)} with the ${runName(k + 1)}`);
    mergeAt(a, buffer, t, runs, k);
  }
}

/** Merge runs[k] with runs[k + 1], the run that follows it in the array, and close the gap in the stack. */
function mergeAt(a: TracedArray, buffer: TracedArray, t: Tracer, runs: Run[], k: number): void {
  const [lo, left] = runs[k];
  const [mid, right] = runs[k + 1];
  merge(a, buffer, lo, mid, mid + right - 1);
  runs[k] = [lo, left + right];
  runs.splice(k + 1, 1);
  a.range(runName(runs.length), 0, -1);
  for (let i = k; i < runs.length; i++) {
    a.range(runName(i), runs[i][0], runs[i][0] + runs[i][1] - 1);
  }
  t.set('run lengths', lengths(runs));
}

/** Merge the sorted runs a[lo..mid-1] and a[mid..hi]: copy both into the buffer and write them back in order. */
function merge(a: TracedArray, buffer: TracedArray, lo: number, mid: number, hi: number): void {
  const left = mid - lo;
  const count = hi - lo + 1;
  buffer.range('left run', 0, left - 1);
  buffer.range('right run', left, count - 1);
  for (let i = 0; i < count; i++) {
    buffer.set(i, a.get(lo + i));
  }
  let i = 0;
  let j = left;
  let k = lo;
  while (i < left) { // once the left run is used up, what remains of the right run is already in place
    // Take from the right run only if its value is strictly smaller, so equal values keep their order.
    if (j < count && buffer.less(j, i)) {
      a.set(k, buffer.get(j));
      j++;
    } else {
      a.set(k, buffer.get(i));
      i++;
    }
    k++;
  }
  buffer.range('left run', 0, -1);
  buffer.range('right run', 0, -1);
  buffer.extent(0, buffer.size());
}

/** What the run at this height of the stack is called on screen: "1st run" is the bottom one. */
function runName(depth: number): string {
  const suffixes = ['st', 'nd', 'rd'];
  return `${depth + 1}${depth < 3 ? suffixes[depth] : 'th'} run`;
}

function lengths(runs: Run[]): string {
  return runs.map(([, length]) => String(length)).join(', ');
}

export function run(input: { values: number[]; min_run: number }, t: Tracer): void {
  timsort(t.array('a', input.values), t, input.min_run);
}
