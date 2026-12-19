// Subset sum: can some of the numbers be chosen so that they add up to the target?
import type { Tracer } from '#algoviz';

/** Return the indices of values that add up to target, or null if no subset does. */
export function subsetSum(values: number[], target: number, t: Tracer): number[] | null {
  const n = values.length;
  const sums: string[] = [];
  for (let s = 0; s <= target; s++) {
    sums.push(String(s));
  }
  const dp = t.table('dp', ['none', ...values.map(String)], sums);
  dp.set(0, 0, 1); // choosing nothing adds up to 0
  for (let s = 1; s <= target; s++) {
    dp.set(0, s, 0);
  }

  for (let i = 1; i <= n; i++) {
    const value = values[i - 1];
    for (let s = 0; s <= target; s++) {
      let reachable = dp.get(i - 1, s); // without this number
      if (reachable === 0 && value <= s) {
        reachable = dp.get(i - 1, s - value); // with this number
      }
      dp.set(i, s, reachable);
    }
  }

  if (dp.value(n, target) === 0) {
    t.note('No subset adds up to the target');
    return null;
  }

  // Walk back from the corner: a number is needed only where the cell above holds 0.
  const chosen: number[] = [];
  let s = target;
  for (let i = n; i > 0; i--) {
    if (dp.value(i - 1, s) === 1) {
      dp.mark(i, s, 'visited');
    } else {
      dp.mark(i, s, 'path');
      chosen.push(i - 1);
      s -= values[i - 1];
    }
  }
  chosen.reverse();
  return chosen;
}

export function run(input: { values: number[]; target: number }, t: Tracer): void {
  subsetSum(input.values, input.target, t);
}
