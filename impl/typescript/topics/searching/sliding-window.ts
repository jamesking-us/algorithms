// Sliding window: the largest sum of k consecutive values, in one pass.
import type { TracedArray, Tracer } from '#algoviz';

/** Return the largest sum of any k consecutive values. Requires 1 <= k <= a.size(). */
export function maxWindowSum(a: TracedArray, t: Tracer, k: number): number {
  t.set('k', k);
  a.range('window', 0, k - 1);
  let total = 0;
  for (let i = 0; i < k; i++) {
    total += a.get(i);
  }
  t.set('sum', total);
  let best = total;
  let bestStart = 0;
  t.set('best', best);
  a.pointer('best', bestStart);

  for (let right = k; right < a.size(); right++) {
    const left = right - k + 1;
    total += a.get(right); // this value enters the window
    total -= a.get(left - 1); // this value leaves it
    a.range('window', left, right);
    t.set('sum', total);
    if (total > best) {
      best = total;
      bestStart = left;
      t.set('best', best);
      a.pointer('best', bestStart);
    }
  }

  a.range('window', bestStart, bestStart + k - 1);
  for (let i = bestStart; i < bestStart + k; i++) {
    a.mark(i, 'path');
  }
  return best;
}

export function run(input: { values: number[]; k: number }, t: Tracer): void {
  maxWindowSum(t.array('a', input.values), t, input.k);
}
