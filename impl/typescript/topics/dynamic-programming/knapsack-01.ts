// 0/1 knapsack: the most valuable set of items that fits, where each item is taken or left.
import type { Tracer } from '#algoviz';

/** Return the indices of a most valuable set of items whose total weight fits in capacity. */
export function knapsack(weights: number[], values: number[], capacity: number, t: Tracer): number[] {
  const n = weights.length;
  const rowLabels = ['none', ...weights.map((w, k) => `w${w} v${values[k]}`)];
  const colLabels: string[] = [];
  for (let c = 0; c <= capacity; c++) {
    colLabels.push(String(c));
  }
  const dp = t.table('dp', rowLabels, colLabels);
  for (let c = 0; c <= capacity; c++) {
    dp.set(0, c, 0); // with no items to choose from, the knapsack is worth nothing
  }

  for (let i = 1; i <= n; i++) {
    const weight = weights[i - 1];
    const value = values[i - 1];
    for (let c = 0; c <= capacity; c++) {
      const skip = dp.get(i - 1, c);
      if (weight > c) {
        dp.set(i, c, skip); // the item does not fit
      } else {
        const rest = dp.get(i - 1, c - weight);
        dp.set(i, c, Math.max(skip, rest + value));
      }
    }
  }
  t.set('best value', dp.value(n, capacity));

  // Walk back from the corner: a value that differs from the one above means the item was taken.
  const taken: number[] = [];
  let c = capacity;
  for (let i = n; i > 0; i--) {
    if (dp.value(i, c) !== dp.value(i - 1, c)) {
      dp.mark(i, c, 'path');
      taken.push(i - 1);
      c -= weights[i - 1];
    } else {
      dp.mark(i, c, 'visited');
    }
  }
  taken.reverse();
  return taken;
}

export function run(input: { weights: number[]; values: number[]; capacity: number }, t: Tracer): void {
  knapsack(input.weights, input.values, input.capacity, t);
}
