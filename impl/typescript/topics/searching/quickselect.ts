// Quickselect: the value that sorting would put at index k, without sorting everything.
import type { TracedArray, Tracer } from '#algoviz';

/**
 * Return the k-th smallest value, counting from k = 0 for the minimum.
 *
 * Rearranges a so that the answer is at index k. Requires 0 <= k < a.size().
 */
export function quickselect(a: TracedArray, t: Tracer, k: number): number {
  t.set('k', k);
  a.pointer('k', k);
  let lo = 0;
  let hi = a.size() - 1;
  while (lo < hi) {
    a.range('search', lo, hi);
    const p = partition(a, lo, hi);
    if (p === k) {
      break;
    }
    if (k < p) {
      hi = p - 1;
    } else {
      lo = p + 1;
    }
  }
  a.range('search', k, k);
  const answer = a.get(k);
  a.mark(k, 'path');
  return answer;
}

/** Move everything smaller than the pivot to its left; return the pivot's index. */
function partition(a: TracedArray, lo: number, hi: number): number {
  a.mark(hi, 'pivot');
  let i = lo;
  for (let j = lo; j < hi; j++) {
    if (a.less(j, hi)) {
      a.swap(i, j);
      i++;
    }
  }
  a.swap(i, hi);
  a.mark(i, 'done');
  return i;
}

export function run(input: { values: number[]; k: number }, t: Tracer): void {
  quickselect(t.array('a', input.values), t, input.k);
}
