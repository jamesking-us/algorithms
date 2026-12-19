// Maximum subarray by divide and conquer: the best run lies in the left half, the right half, or across the middle.
import type { TracedArray, Tracer } from '#algoviz';

/** A run as (start, end, sum). */
type Run = [number, number, number];

/** Return (lo, hi, total): a[lo..hi] has the largest sum of any non-empty run in a. */
export function maxSubarray(a: TracedArray, t: Tracer): Run {
  const [lo, hi, total] = bestIn(a, t, 0, a.size() - 1);
  a.range('subarray', 0, -1);
  a.range('crossing', 0, -1);
  a.range('best', lo, hi);
  for (let i = lo; i < hi + 1; i++) {
    a.mark(i, 'path');
  }
  t.set('best sum', total);
  return [lo, hi, total];
}

/** The run with the largest sum inside a[lo..hi], as (start, end, sum). */
function bestIn(a: TracedArray, t: Tracer, lo: number, hi: number): Run {
  t.enter('best', { lo, hi });
  a.range('subarray', lo, hi);
  if (lo === hi) {
    const answer: Run = [lo, lo, a.get(lo)]; // one value: the only run there is
    t.exit();
    return answer;
  }
  const mid = Math.floor((lo + hi) / 2);
  const left = bestIn(a, t, lo, mid);
  const right = bestIn(a, t, mid + 1, hi);
  a.range('subarray', lo, hi);
  const crossing = bestCrossing(a, lo, mid, hi);
  t.set('left best', left[2]);
  t.set('crossing best', crossing[2]);
  t.set('right best', right[2]);
  let answer = left; // on a tie, left beats crossing and crossing beats right
  if (crossing[2] > answer[2]) {
    answer = crossing;
  }
  if (right[2] > answer[2]) {
    answer = right;
  }
  a.range('crossing', 0, -1);
  t.exit();
  return answer;
}

/** The best run that contains both a[mid] and a[mid + 1]: the best end leftwards plus the best end rightwards. */
function bestCrossing(a: TracedArray, lo: number, mid: number, hi: number): Run {
  a.pointer('mid', mid);
  let total = 0;
  let leftSum = 0;
  let start = mid;
  for (let i = mid; i > lo - 1; i--) {
    total += a.get(i);
    if (i === mid || total > leftSum) { // the run must hold a[mid], so its first sum always counts
      leftSum = total;
      start = i;
      a.range('crossing', start, mid);
    }
  }
  total = 0;
  let rightSum = 0;
  let end = mid + 1;
  for (let j = mid + 1; j < hi + 1; j++) {
    total += a.get(j);
    if (j === mid + 1 || total > rightSum) {
      rightSum = total;
      end = j;
      a.range('crossing', start, end);
    }
  }
  a.pointer('mid', -1);
  return [start, end, leftSum + rightSum];
}

export function run(input: { values: number[] }, t: Tracer): void {
  maxSubarray(t.array('values', input.values), t);
}
