// Superposition: a layer with 2 hidden numbers learns to carry more than 2 features, if the features are sparse.
//
// The toy model squeezes n features through 2 hidden dimensions and back: h = W·x, then x' = ReLU(Wᵀ·h + b).
// Column i of W is the direction feature i is given on the plane. Gradient descent with momentum trains W and
// b on examples in which each feature is absent with probability `sparsity`, to rebuild every feature, each
// weighted by its importance. Nothing tells the model how to arrange the directions: the pentagon is learned.
import { Prng, type PlaneSpec, type TracedGrid, type TracedPlane, type Tracer } from '#algoviz';

/** Each feature is 0 with probability `sparsity`, and otherwise uniform between 0 and 1. */
function makeExamples(prng: Prng, count: number, features: number, sparsity: number): number[][] {
  const examples: number[][] = [];
  for (let e = 0; e < count; e++) {
    const x: number[] = [];
    for (let i = 0; i < features; i++) {
      const value = prng.nextDouble();
      const keep = prng.nextDouble();
      x.push(keep >= sparsity ? value : 0.0);
    }
    examples.push(x);
  }
  return examples;
}

/** An array of `rows` rows of `cols` zeros. */
function zeros(rows: number, cols: number): number[][] {
  const result: number[][] = [];
  for (let r = 0; r < rows; r++) {
    result.push(new Array<number>(cols).fill(0.0));
  }
  return result;
}

/** W has one row per hidden dimension and one column per feature; b has one bias per feature. */
class ToyModel {
  readonly w: number[][] = [];
  readonly b: number[];
  readonly wVelocity: number[][];
  readonly bVelocity: number[];

  constructor(features: number, hidden: number, prng: Prng, scale: number) {
    for (let k = 0; k < hidden; k++) {
      const row: number[] = [];
      for (let i = 0; i < features; i++) {
        row.push(prng.nextGaussian() * scale);
      }
      this.w.push(row);
    }
    this.b = new Array<number>(features).fill(0.0);
    this.wVelocity = zeros(hidden, features);
    this.bVelocity = new Array<number>(features).fill(0.0);
  }

  /** h = W·x: every feature present adds its own direction, scaled by its value. */
  squeeze(x: number[]): number[] {
    const h: number[] = [];
    for (const row of this.w) {
      let total = 0.0;
      for (let i = 0; i < x.length; i++) {
        total += row[i] * x[i];
      }
      h.push(total);
    }
    return h;
  }

  /** Wᵀ·h + b: how far h reaches along each feature's direction, plus that feature's bias. */
  scores(h: number[]): number[] {
    const z: number[] = [];
    for (let i = 0; i < this.b.length; i++) {
      let total = this.b[i];
      for (let k = 0; k < h.length; k++) {
        total += this.w[k][i] * h[k];
      }
      z.push(total);
    }
    return z;
  }

  /** x' = ReLU(Wᵀ·W·x + b). The ReLU throws away small negative leftovers from other features. */
  rebuild(x: number[]): number[] {
    return this.scores(this.squeeze(x)).map((z) => Math.max(z, 0.0));
  }

  /** The squared error of the rebuilt features, each weighted by its importance, averaged over examples. */
  loss(examples: number[][], importance: number[]): number {
    let total = 0.0;
    for (const x of examples) {
      const y = this.rebuild(x);
      for (let i = 0; i < x.length; i++) {
        total += importance[i] * (y[i] - x[i]) * (y[i] - x[i]);
      }
    }
    return total / examples.length;
  }

  /** One step of gradient descent with momentum on all the examples. */
  step(examples: number[][], importance: number[], rate: number, momentum: number): void {
    const features = this.b.length;
    const hidden = this.w.length;
    const wSlope = zeros(hidden, features);
    const bSlope = new Array<number>(features).fill(0.0);
    for (const x of examples) {
      const h = this.squeeze(x);
      const z = this.scores(h);
      // The slope of the loss at each output; a ReLU that is switched off passes nothing back.
      const delta: number[] = [];
      for (let i = 0; i < features; i++) {
        delta.push(z[i] > 0.0 ? 2.0 * importance[i] * (z[i] - x[i]) : 0.0);
      }
      for (let i = 0; i < features; i++) {
        bSlope[i] += delta[i];
      }
      for (let k = 0; k < hidden; k++) {
        let back = 0.0; // the error as seen from hidden dimension k
        for (let i = 0; i < features; i++) {
          back += this.w[k][i] * delta[i];
        }
        for (let i = 0; i < features; i++) {
          // W is used twice: to read h out (h[k] * delta[i]) and to write it (back * x[i]).
          wSlope[k][i] += h[k] * delta[i] + back * x[i];
        }
      }
    }
    const count = examples.length;
    for (let k = 0; k < hidden; k++) {
      for (let i = 0; i < features; i++) {
        this.wVelocity[k][i] = momentum * this.wVelocity[k][i] - (rate * wSlope[k][i]) / count;
        this.w[k][i] += this.wVelocity[k][i];
      }
    }
    for (let i = 0; i < features; i++) {
      this.bVelocity[i] = momentum * this.bVelocity[i] - (rate * bSlope[i]) / count;
      this.b[i] += this.bVelocity[i];
    }
  }

  /** (WᵀW)[i][j]: how strongly feature j shows up in the output for feature i. */
  overlap(i: number, j: number): number {
    let total = 0.0;
    for (const row of this.w) {
      total += row[i] * row[j];
    }
    return total;
  }
}

/** Each feature's direction as a point with a line from the origin. */
function draw(model: ToyModel, names: string[], plane: TracedPlane, points: number[]): void {
  for (let i = 0; i < points.length; i++) {
    const x = model.w[0][i];
    const y = model.w[1][i];
    plane.move(points[i], x, y);
    plane.path(names[i], [
      [0.0, 0.0],
      [x, y],
    ]);
  }
}

/** Features whose direction is at least half a unit long: the model rebuilds these. */
function countKept(model: ToyModel): number {
  let kept = 0;
  for (let i = 0; i < model.b.length; i++) {
    if (model.overlap(i, i) >= 0.25) {
      kept += 1;
    }
  }
  return kept;
}

/** x rounded to two decimals, so that the table shows short numbers. */
function twoDecimals(x: number): number {
  const scaled = x * 100.0;
  const whole = scaled >= 0.0 ? Math.trunc(scaled + 0.5) : -Math.trunc(-scaled + 0.5);
  return whole / 100.0;
}

/** W transpose W, and the biases in a last column. */
function showOverlap(model: ToyModel, table: TracedGrid): void {
  const features = model.b.length;
  for (let i = 0; i < features; i++) {
    for (let j = 0; j < features; j++) {
      table.setReal(i, j, twoDecimals(model.overlap(i, j)));
    }
    table.setReal(i, features, twoDecimals(model.b[i]));
  }
}

interface Input {
  names: string[];
  importance: number[];
  seed: number;
  examples: number;
  sparsity: number;
  start: number;
  plane: PlaneSpec;
  epochs: number;
  every: number;
  rate: number;
  momentum: number;
}

export function run(input: Input, t: Tracer): void {
  const names = input.names;
  const importance = input.importance;
  const features = names.length;
  const prng = new Prng(input.seed);
  const examples = makeExamples(prng, input.examples, features, input.sparsity);
  const model = new ToyModel(features, 2, prng, input.start);

  const plane = t.plane('directions', input.plane);
  const points: number[] = [];
  for (let i = 0; i < features; i++) {
    const point = plane.add(model.w[0][i], model.w[1][i], names[i]);
    plane.group(point, i);
    plane.path(names[i], [
      [0.0, 0.0],
      [model.w[0][i], model.w[1][i]],
    ]);
    points.push(point);
  }
  const chart = t.plot('loss', ['loss'], 'epoch', 'weighted squared error');
  t.set('sparsity', input.sparsity);
  t.set('epoch', 0);
  chart.add('loss', 0, model.loss(examples, importance));

  const epochs = input.epochs;
  const every = input.every;
  for (let epoch = 1; epoch <= epochs; epoch++) {
    model.step(examples, importance, input.rate, input.momentum);
    if (epoch % every === 0 || epoch === epochs) {
      t.set('epoch', epoch);
      draw(model, names, plane, points);
      chart.add('loss', epoch, model.loss(examples, importance));
    }
  }

  // W transpose W: 1 on the diagonal means the feature is rebuilt, anything off it is interference.
  const table = t.table('overlap', names, [...names, 'bias']);
  showOverlap(model, table);
  const kept = countKept(model);
  t.set('features kept', kept);
  if (kept > 2) {
    t.note(`${kept} features share 2 dimensions: they cannot all be at right angles, so some of them overlap`);
  } else {
    t.note(`${kept} of ${features} features keep a direction; the others are left with almost none`);
  }
}
