// Gated recurrent unit: one GRU cell unrolled over a short sequence, with two gates deciding what to keep and what to replace.
//
// At every step the cell reads the input x and its previous state h, and computes three numbers, each from its
// own weights: the reset gate r and the update gate z (sigmoids, between 0 and 1) and a candidate n (tanh,
// between -1 and 1). The reset gate decides how much of the old state the candidate may see: n is computed
// from x and r * h. The new state is z * h + (1 - z) * n: keep a fraction z of the old state and fill the rest
// with the candidate. There is no separate memory as in an LSTM: the state h is both the memory and the output.
import { fmath, type TracedGrid, type Tracer } from '#algoviz';

const GATES = ['reset', 'update', 'candidate'];
const ROWS = ['x', 'reset r', 'update z', 'r * h', 'candidate n', 'hidden h'];

/** w_x * x + w_h * h + bias, with the weights read from row `row`. */
function weightedSum(weights: TracedGrid, row: number, x: number, h: number): number {
  const wX = weights.getReal(row, 0);
  const wH = weights.getReal(row, 1);
  const bias = weights.getReal(row, 2);
  return wX * x + wH * h + bias;
}

/** Step k of the sequence: from the input and the state before, the new state. */
function step(weights: TracedGrid, table: TracedGrid, k: number, x: number, h: number): number {
  const r = fmath.sigmoid(weightedSum(weights, 0, x, h));
  table.setReal(1, k, r);
  const z = fmath.sigmoid(weightedSum(weights, 1, x, h));
  table.setReal(2, k, z);
  const seen = r * h; // the part of the old state the candidate is allowed to see
  table.setReal(3, k, seen);
  const n = fmath.tanh(weightedSum(weights, 2, x, seen));
  table.setReal(4, k, n);
  h = z * h + (1.0 - z) * n; // keep a fraction z of the old state, take the rest from the candidate
  table.setReal(5, k, h);
  return h;
}

interface Input {
  weights: number[][];
  sequence: number[];
}

export function run(input: Input, t: Tracer): void {
  const weights = t.grid('weights', { values: input.weights, row_labels: GATES, col_labels: ['w_x', 'w_h', 'bias'] });
  // One column per step, and column 0 for the state before the first step. Row 0 holds the inputs.
  const xs = input.sequence;
  const values: (number | null)[][] = [[null, ...xs]];
  for (let r = 0; r < ROWS.length - 1; r++) {
    values.push(new Array<number | null>(xs.length + 1).fill(null));
  }
  const colLabels: string[] = [];
  for (let k = 0; k < xs.length + 1; k++) {
    colLabels.push(String(k));
  }
  const table = t.grid('steps', { values, row_labels: ROWS, col_labels: colLabels });
  const chart = t.plot('state', ['hidden h', 'update z'], 'step', 'value');
  let h = 0.0;
  table.setReal(5, 0, h);
  chart.add('hidden h', 0, h);
  for (let k = 1; k < xs.length + 1; k++) {
    const x = table.getReal(0, k);
    h = step(weights, table, k, x, h);
    chart.add('hidden h', k, h);
    chart.add('update z', k, table.realValue(2, k));
  }
}
