// Low-rank adaptation (LoRA): leave a trained weight matrix W frozen and learn a small correction B·A beside it.
//
// The adapted layer computes (W + B·A)·x. Only the thin matrices B (outputs x rank) and A (rank x inputs)
// are trained, by gradient descent on a small regression task whose targets come from W plus a wanted
// change; W itself is never written.
import { Prng, type GridSpec, type TracedGrid, type Tracer } from '#algoviz';

/** The matrix applied to a vector. */
function times(matrix: number[][], x: number[]): number[] {
  const result: number[] = [];
  for (const row of matrix) {
    let total = 0.0;
    for (let j = 0; j < x.length; j++) {
      total += row[j] * x[j];
    }
    result.push(total);
  }
  return result;
}

/** The update B·A as a full matrix: every row of B against every column of A. */
function product(b: number[][], a: number[][]): number[][] {
  const result: number[][] = [];
  for (let i = 0; i < b.length; i++) {
    const row: number[] = [];
    for (let j = 0; j < a[0].length; j++) {
      let total = 0.0;
      for (let k = 0; k < a.length; k++) {
        total += b[i][k] * a[k][j];
      }
      row.push(total);
    }
    result.push(row);
  }
  return result;
}

/** The frozen matrix W and the trainable pair B, A. B starts at zero, so the update B·A starts at zero too. */
class Adapter {
  frozen: number[][];
  a: number[][];
  b: number[][];

  constructor(frozen: number[][], rank: number, prng: Prng) {
    this.frozen = frozen;
    const outputs = frozen.length;
    const inputs = frozen[0].length;
    this.a = [];
    for (let k = 0; k < rank; k++) {
      const row: number[] = [];
      for (let j = 0; j < inputs; j++) {
        row.push((prng.nextDouble() - 0.5) * 0.6);
      }
      this.a.push(row);
    }
    this.b = Array.from({ length: outputs }, () => new Array<number>(rank).fill(0.0));
  }

  /** The layer's output W·x + B·(A·x), and A·x, which the slopes need. */
  forward(x: number[]): [number[], number[]] {
    const squeezed = times(this.a, x);
    const base = times(this.frozen, x);
    const extra = times(this.b, squeezed);
    return [base.map((value, i) => value + extra[i]), squeezed];
  }

  /** Half the squared error, averaged over the examples. */
  loss(xs: number[][], ys: number[][]): number {
    let total = 0.0;
    for (let n = 0; n < xs.length; n++) {
      const [out] = this.forward(xs[n]);
      for (let i = 0; i < out.length; i++) {
        total += (out[i] - ys[n][i]) * (out[i] - ys[n][i]);
      }
    }
    return total / (2 * xs.length);
  }

  /** One step of gradient descent on A and B. No slope is computed for W: it is frozen. */
  step(xs: number[][], ys: number[][], rate: number): void {
    const rank = this.a.length;
    const slopeA = Array.from({ length: rank }, () => new Array<number>(this.a[0].length).fill(0.0));
    const slopeB = Array.from({ length: this.b.length }, () => new Array<number>(rank).fill(0.0));
    for (let n = 0; n < xs.length; n++) {
      const [out, squeezed] = this.forward(xs[n]);
      const error = out.map((value, i) => value - ys[n][i]);
      for (let i = 0; i < error.length; i++) {
        for (let k = 0; k < rank; k++) {
          slopeB[i][k] += error[i] * squeezed[k];
        }
      }
      for (let k = 0; k < rank; k++) {
        let back = 0.0; // the error as seen through column k of B
        for (let i = 0; i < error.length; i++) {
          back += this.b[i][k] * error[i];
        }
        for (let j = 0; j < xs[n].length; j++) {
          slopeA[k][j] += back * xs[n][j];
        }
      }
    }
    for (let k = 0; k < rank; k++) {
      for (let j = 0; j < this.a[k].length; j++) {
        this.a[k][j] -= (rate * slopeA[k][j]) / xs.length;
      }
    }
    for (let i = 0; i < this.b.length; i++) {
      for (let k = 0; k < rank; k++) {
        this.b[i][k] -= (rate * slopeB[i][k]) / xs.length;
      }
    }
  }
}

/** The labels 1, 2, ... for the rows or columns of a table. */
function numbered(count: number): string[] {
  return Array.from({ length: count }, (_, k) => String(k + 1));
}

function show(table: TracedGrid, values: number[][]): void {
  for (let r = 0; r < values.length; r++) {
    for (let c = 0; c < values[r].length; c++) {
      table.setReal(r, c, values[r][c]);
    }
  }
}

interface Input {
  frozen: GridSpec;
  wanted: GridSpec;
  examples: number;
  seed: number;
  learning_rate: number;
  epochs: number;
  every: number;
  plot_every: number;
  rank: number;
}

export function run(input: Input, t: Tracer): void {
  const frozenTable = t.grid('W (frozen)', input.frozen);
  const wantedTable = t.grid('wanted change', input.wanted);
  const outputs = frozenTable.rows();
  const inputs = frozenTable.cols();
  const frozen = Array.from({ length: outputs }, (_, r) => Array.from({ length: inputs }, (_, c) => frozenTable.realValue(r, c)));
  const wanted = Array.from({ length: outputs }, (_, r) => Array.from({ length: inputs }, (_, c) => wantedTable.realValue(r, c)));
  const rank = input.rank;
  const prng = new Prng(input.seed);
  const model = new Adapter(frozen, rank, prng);

  // The task: examples whose targets come from the matrix the fine-tuning should reach, W + the wanted change.
  const goal = frozen.map((row, r) => row.map((value, c) => value + wanted[r][c]));
  const xs: number[][] = [];
  for (let n = 0; n < input.examples; n++) {
    const x: number[] = [];
    for (let j = 0; j < inputs; j++) {
      x.push(prng.nextDouble() * 2.0 - 1.0);
    }
    xs.push(x);
  }
  const ys = xs.map((x) => times(goal, x));

  const updateTable = t.table('B·A', numbered(outputs), numbered(inputs));
  const bTable = t.table('B', numbered(outputs), numbered(rank));
  const aTable = t.table('A', numbered(rank), numbered(inputs));
  const chart = t.plot('loss', ['loss'], 'epoch', 'half mean squared error');
  t.set('numbers in W', outputs * inputs);
  t.set('numbers trained', rank * (outputs + inputs));
  show(bTable, model.b);
  show(aTable, model.a);
  show(updateTable, product(model.b, model.a));

  const epochs = input.epochs;
  const every = input.every;
  const plotEvery = input.plot_every;
  const rate = input.learning_rate;
  for (let epoch = 1; epoch <= epochs; epoch++) {
    if ((epoch - 1) % plotEvery === 0) {
      chart.add('loss', epoch - 1, model.loss(xs, ys));
    }
    model.step(xs, ys, rate);
    if (epoch % every === 0 || epoch === epochs) {
      t.set('epoch', epoch);
      show(bTable, model.b);
      show(aTable, model.a);
      show(updateTable, product(model.b, model.a));
    }
  }
  const final = model.loss(xs, ys);
  chart.add('loss', epochs, final);
  t.set('loss', final);
  let gap = 0.0; // the largest difference between the learned update and the wanted change
  const learned = product(model.b, model.a);
  for (let r = 0; r < outputs; r++) {
    for (let c = 0; c < inputs; c++) {
      gap = Math.max(gap, Math.abs(learned[r][c] - wanted[r][c]));
    }
  }
  t.set('largest gap', gap);
  if (gap < 0.05) {
    t.note(`B·A matches the wanted change with ${rank * (outputs + inputs)} trained numbers; W's ${outputs * inputs} were never written`);
  } else {
    t.note(`Rank ${rank} cannot reach the wanted change: the loss has stopped falling above zero`);
  }
}
