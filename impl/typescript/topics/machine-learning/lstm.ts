// LSTM: one long short-term memory cell unrolled over a short sequence, with its gates deciding what to forget, write and show.
//
// At every step the cell reads the input x and its own previous output h, and computes four numbers, each
// from its own weights: the forget gate f, the input gate i and the output gate o (sigmoids, between 0 and 1)
// and a candidate value g (tanh, between -1 and 1). The memory c is then f * c + i * g: keep a fraction f of
// what was there and write a fraction i of the candidate. The output is h = o * tanh(c). Because c is carried
// forward by multiplication with f alone, it can hold a value unchanged for as long as f stays near 1.
import { fmath, type TracedGrid, type Tracer } from '#algoviz';

const GATES = ['forget', 'input', 'candidate', 'output'];
const ROWS = ['x', 'forget f', 'input i', 'candidate g', 'output o', 'cell c', 'hidden h'];

/** The weighted sum for one gate: w_x * x + w_h * h + bias, with the weights read from row `row`. */
function gate(weights: TracedGrid, row: number, x: number, h: number): number {
  const wX = weights.getReal(row, 0);
  const wH = weights.getReal(row, 1);
  const bias = weights.getReal(row, 2);
  return wX * x + wH * h + bias;
}

/** Step k of the sequence: from the input and the state before, the new cell state and output. */
function step(weights: TracedGrid, table: TracedGrid, k: number, x: number, c: number, h: number): [number, number] {
  const f = fmath.sigmoid(gate(weights, 0, x, h));
  table.setReal(1, k, f);
  const i = fmath.sigmoid(gate(weights, 1, x, h));
  table.setReal(2, k, i);
  const g = fmath.tanh(gate(weights, 2, x, h));
  table.setReal(3, k, g);
  const o = fmath.sigmoid(gate(weights, 3, x, h));
  table.setReal(4, k, o);
  c = f * c + i * g; // keep part of the old memory, write part of the candidate
  table.setReal(5, k, c);
  h = o * fmath.tanh(c); // show part of the memory
  table.setReal(6, k, h);
  return [c, h];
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
  const chart = t.plot('state', ['cell c', 'hidden h'], 'step', 'value');
  let c = 0.0;
  let h = 0.0;
  table.setReal(5, 0, c);
  table.setReal(6, 0, h);
  chart.add('cell c', 0, c);
  chart.add('hidden h', 0, h);
  for (let k = 1; k < xs.length + 1; k++) {
    const x = table.getReal(0, k);
    [c, h] = step(weights, table, k, x, c, h);
    chart.add('cell c', k, c);
    chart.add('hidden h', k, h);
  }
}
