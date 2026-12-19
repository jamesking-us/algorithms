// Matrix-chain multiplication: the order of multiplying a chain of matrices that costs least.
import type { TracedGrid, Tracer } from '#algoviz';

/**
 * Matrix k (counting from 0) has dims[k] rows and dims[k + 1] columns.
 *
 * Return the fewest scalar multiplications that multiply the whole chain, and an order
 * that achieves it, written with brackets.
 */
export function matrixChain(dims: number[], t: Tracer): [number, string] {
  const n = dims.length - 1;
  const names: string[] = []; // the matrices are called A, B, C, ...
  for (let k = 0; k < n; k++) {
    names.push(String.fromCharCode('A'.charCodeAt(0) + k));
  }
  const rowLabels = names.map((name, k) => `${name} ${dims[k]}x${dims[k + 1]}`);
  const dp = t.table('dp', rowLabels, names); // dp[i][j]: the cheapest way to multiply matrices i..j
  const split = names.map(() => new Array<number>(n).fill(0)); // where that cheapest way makes its last multiplication
  for (let i = 0; i < n; i++) {
    dp.set(i, i, 0); // a single matrix needs no multiplication
  }

  for (let length = 2; length <= n; length++) {
    t.set('chain length', length);
    for (let i = 0; i < n - length + 1; i++) {
      const j = i + length - 1;
      let best = -1;
      for (let k = i; k < j; k++) {
        const left = dp.get(i, k);
        const right = dp.get(k + 1, j);
        const cost = left + right + dims[i] * dims[k + 1] * dims[j + 1];
        if (best === -1 || cost < best) {
          best = cost;
          split[i][j] = k;
        }
      }
      dp.set(i, j, best);
    }
  }
  const cheapest = dp.value(0, n - 1);
  t.set('cost', cheapest);
  const order = parenthesize(dp, split, names, 0, n - 1);
  t.set('order', order);
  return [cheapest, order];
}

/** Mark the subchains that the best order multiplies, and write that order with brackets. */
function parenthesize(dp: TracedGrid, split: number[][], names: string[], i: number, j: number): string {
  if (i === j) {
    return names[i];
  }
  dp.mark(i, j, 'path');
  const k = split[i][j];
  const left = parenthesize(dp, split, names, i, k);
  const right = parenthesize(dp, split, names, k + 1, j);
  return '(' + left + ' ' + right + ')';
}

export function run(input: { dims: number[] }, t: Tracer): void {
  matrixChain(input.dims, t);
}
