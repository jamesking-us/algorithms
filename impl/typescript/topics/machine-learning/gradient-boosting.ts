// Gradient boosting: fit a one-split tree to what the model still gets wrong, add a fraction of it, and repeat.
import type { PlaneSpec, TracedPlane, TracedPlot, Tracer } from '#algoviz';

/** A regression tree with one split: `left` for x below the threshold, `right` from it on. */
class Stump {
  readonly threshold: number;
  readonly left: number;
  readonly right: number;

  constructor(threshold: number, left: number, right: number) {
    this.threshold = threshold;
    this.left = left;
    this.right = right;
  }

  predict(x: number): number {
    return x < this.threshold ? this.left : this.right;
  }
}

/**
 * The stump with the smallest squared error on the targets. null if every x is the same.
 *
 * Each side predicts the mean of its targets. A threshold is tried halfway between each two
 * neighbouring x values; of equally good ones the first wins.
 */
function fitStump(xs: number[], targets: number[]): Stump | null {
  const values = [...new Set(xs)].sort((a, b) => a - b);
  let best: Stump | null = null;
  let bestError = 0.0;
  for (let k = 0; k < values.length - 1; k++) {
    const threshold = (values[k] + values[k + 1]) / 2.0;
    let leftSum = 0.0;
    let leftCount = 0;
    let rightSum = 0.0;
    let rightCount = 0;
    for (let i = 0; i < xs.length; i++) {
      if (xs[i] < threshold) {
        leftSum += targets[i];
        leftCount += 1;
      } else {
        rightSum += targets[i];
        rightCount += 1;
      }
    }
    const stump = new Stump(threshold, leftSum / leftCount, rightSum / rightCount);
    let error = 0.0;
    for (let i = 0; i < xs.length; i++) {
      const miss = targets[i] - stump.predict(xs[i]);
      error += miss * miss;
    }
    if (best === null || error < bestError) {
      best = stump;
      bestError = error;
    }
  }
  return best;
}

/** What the boosted model predicts at x: the starting constant plus a fraction of every stump, in order. */
function modelValue(base: number, rate: number, stumps: Stump[], x: number): number {
  let value = base;
  for (const stump of stumps) {
    value += rate * stump.predict(x);
  }
  return value;
}

/** The model as a staircase across the plane: flat between thresholds, a step at each one. */
function modelLine(plane: TracedPlane, base: number, rate: number, stumps: Stump[]): [number, number][] {
  const thresholds = [...new Set(stumps.map((stump) => stump.threshold))].sort((a, b) => a - b);
  const line: [number, number][] = [];
  let start = plane.xMin();
  for (const threshold of thresholds) {
    const value = modelValue(base, rate, stumps, start);
    line.push([start, value]);
    line.push([threshold, value]);
    start = threshold;
  }
  const value = modelValue(base, rate, stumps, start);
  line.push([start, value]);
  line.push([plane.xMax(), value]);
  return line;
}

function stumpLine(plane: TracedPlane, stump: Stump): [number, number][] {
  return [
    [plane.xMin(), stump.left],
    [stump.threshold, stump.left],
    [stump.threshold, stump.right],
    [plane.xMax(), stump.right],
  ];
}

function meanSquaredError(residuals: number[]): number {
  let total = 0.0;
  for (const r of residuals) {
    total += r * r;
  }
  return total / residuals.length;
}

/** Boost stumps for squared error. Return the starting constant and the stumps, in the order they were added. */
function gradientBoosting(
  data: TracedPlane,
  errors: TracedPlane,
  chart: TracedPlot,
  t: Tracer,
  xs: number[],
  ys: number[],
  rate: number,
  rounds: number,
): [number, Stump[]] {
  // Start from the best constant: the mean.
  let base = 0.0;
  for (const y of ys) {
    base += y;
  }
  base /= ys.length;
  const stumps: Stump[] = [];
  data.path('model', modelLine(data, base, rate, stumps), false, 'path');

  // For squared error the negative gradient is the residual: what is still left to explain.
  const predictions = new Array<number>(xs.length).fill(base);
  const residuals = xs.map((_, i) => ys[i] - base);
  const points = xs.map((x, i) => errors.add(x, residuals[i]));
  chart.add('error', 0, meanSquaredError(residuals));

  for (let round = 1; round <= rounds; round++) {
    t.set('round', round);
    const stump = fitStump(xs, residuals);
    if (stump === null) {
      t.note('Every point has the same x, so no stump can split them: the mean is already the best model');
      break;
    }
    errors.path('stump', stumpLine(errors, stump), false, 'active');
    t.set('threshold', stump.threshold);
    stumps.push(stump);
    // Add a fraction of the stump to the model; every residual shrinks by that much of the stump.
    for (let i = 0; i < xs.length; i++) {
      predictions[i] += rate * stump.predict(xs[i]);
      residuals[i] = ys[i] - predictions[i];
      errors.move(points[i], xs[i], residuals[i]);
    }
    data.path('model', modelLine(data, base, rate, stumps), false, 'path');
    chart.add('error', round, meanSquaredError(residuals));
  }
  return [base, stumps];
}

interface Input {
  plane: PlaneSpec;
  residual_plane: PlaneSpec;
  points: [number, number][];
  learning_rate: number;
  rounds: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('path', 'Model');
  t.legend('active', 'Stump');
  const data = t.plane('data', input.plane);
  const xs: number[] = [];
  const ys: number[] = [];
  for (const [x, y] of input.points) {
    data.add(x, y);
    xs.push(x);
    ys.push(y);
  }
  const errors = t.plane('residuals', input.residual_plane);
  const chart = t.plot('error', ['error'], 'round', 'mean squared error');
  t.set('learning rate', input.learning_rate);
  gradientBoosting(data, errors, chart, t, xs, ys, input.learning_rate, input.rounds);
}
