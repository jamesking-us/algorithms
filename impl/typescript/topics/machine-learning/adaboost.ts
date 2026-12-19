// AdaBoost: train one-question classifiers in turn, each on the points the ones before it got wrong, and let them vote.
import { fmath, type PlaneSpec, type TracedGrid, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

const AXES = ['x', 'y'];

/** Predicts `sign` (+1 or -1) where the coordinate on `axis` is below the threshold, and the opposite elsewhere. */
class Stump {
  readonly axis: number;
  readonly threshold: number;
  readonly sign: number;

  constructor(axis: number, threshold: number, sign: number) {
    this.axis = axis;
    this.threshold = threshold;
    this.sign = sign;
  }

  predict(x: number, y: number): number {
    const value = this.axis === 0 ? x : y;
    return value < this.threshold ? this.sign : -this.sign;
  }
}

/** The number to two decimal places without trailing zeros, written the same way in every language. */
function decimal(value: number): string {
  const hundredths = Math.floor(Math.abs(value) * 100.0 + 0.5);
  let text = String(Math.floor(hundredths / 100));
  if (hundredths % 100 !== 0) {
    text += '.' + String(Math.floor((hundredths % 100) / 10));
    if (hundredths % 10 !== 0) {
      text += String(hundredths % 10);
    }
  }
  return value < 0.0 && hundredths > 0 ? '-' + text : text;
}

/** The stump as a rule, such as "x < 3.5 is +". */
function describe(stump: Stump): string {
  return AXES[stump.axis] + ' < ' + decimal(stump.threshold) + ' is ' + (stump.sign > 0 ? '+' : '-');
}

/**
 * The stump with the smallest weighted error, and that error. null if every point is in the same place.
 *
 * Thresholds lie halfway between neighbouring values on each axis; each is tried both ways
 * round. Of equally good stumps the first one tried wins.
 */
function bestStump(xs: number[], ys: number[], labels: number[], weights: number[]): [Stump | null, number] {
  let best: Stump | null = null;
  let bestError = 0.0;
  for (let axis = 0; axis < 2; axis++) {
    const coordinates = axis === 0 ? xs : ys;
    const values = [...new Set(coordinates)].sort((a, b) => a - b);
    for (let k = 0; k < values.length - 1; k++) {
      const threshold = (values[k] + values[k + 1]) / 2.0;
      for (const sign of [1, -1]) {
        const stump = new Stump(axis, threshold, sign);
        let error = 0.0;
        for (let i = 0; i < xs.length; i++) {
          if (stump.predict(xs[i], ys[i]) !== labels[i]) {
            error += weights[i];
          }
        }
        if (best === null || error < bestError) {
          best = stump;
          bestError = error;
        }
      }
    }
  }
  return [best, bestError];
}

/** The weighted vote at a position: positive means class +, negative class -. */
function score(stumps: Stump[], alphas: number[], x: number, y: number): number {
  let total = 0.0;
  for (let k = 0; k < stumps.length; k++) {
    total += alphas[k] * stumps[k].predict(x, y);
  }
  return total;
}

function boundary(plane: TracedPlane, stump: Stump): [number, number][] {
  if (stump.axis === 0) {
    return [
      [stump.threshold, plane.yMin()],
      [stump.threshold, plane.yMax()],
    ];
  }
  return [
    [plane.xMin(), stump.threshold],
    [plane.xMax(), stump.threshold],
  ];
}

/** Boost stumps for up to `rounds` rounds. Return the stumps and their votes. */
function adaboost(
  plane: TracedPlane,
  table: TracedGrid,
  chart: TracedPlot,
  t: Tracer,
  points: number[],
  labels: number[],
  rounds: number,
): [Stump[], number[]] {
  const n = points.length;
  const xs = points.map((p) => plane.x(p));
  const ys = points.map((p) => plane.y(p));
  const weights = new Array<number>(n).fill(1.0 / n);
  for (let i = 0; i < n; i++) {
    table.setReal(0, i, weights[i]);
  }
  const stumps: Stump[] = [];
  const alphas: number[] = [];
  for (let round = 1; round <= rounds; round++) {
    t.set('round', round);
    const [stump, error] = bestStump(xs, ys, labels, weights);
    if (stump === null) {
      t.note('Every point is in the same place, so no stump can split them');
      break;
    }
    t.set('weighted error', error);
    if (error >= 0.5) {
      t.note('No stump does better than a coin toss on these weights, so boosting stops');
      break;
    }
    // The stump's say in the vote: large when its weighted error is small.
    const alpha = 0.5 * fmath.log((1.0 - error) / Math.max(error, 1e-10));
    t.set('alpha', alpha);
    stumps.push(stump);
    alphas.push(alpha);
    plane.path('round ' + String(round) + ': ' + describe(stump), boundary(plane, stump));

    // Reweight: mistakes are multiplied by e^alpha, hits by e^-alpha, then all are scaled to sum to one.
    const wrong: number[] = [];
    const right: number[] = [];
    let total = 0.0;
    for (let i = 0; i < n; i++) {
      const vote = stump.predict(xs[i], ys[i]);
      if (vote !== labels[i]) {
        wrong.push(points[i]);
      } else {
        right.push(points[i]);
      }
      weights[i] *= fmath.exp(-alpha * labels[i] * vote);
      total += weights[i];
    }
    for (let i = 0; i < n; i++) {
      weights[i] /= total;
      table.setReal(0, i, weights[i]);
    }
    plane.markAll(right, 'idle');
    plane.markAll(wrong, 'target');

    plane.setField(21, 21, (x, y) => score(stumps, alphas, x, y));
    let mistakes = 0;
    for (let i = 0; i < n; i++) {
      if ((score(stumps, alphas, xs[i], ys[i]) > 0.0 ? 1 : -1) !== labels[i]) {
        mistakes += 1;
      }
    }
    chart.add('weighted error', round, error);
    chart.add("vote's error", round, mistakes / n);
    if (error === 0.0) {
      t.note('This stump alone classifies every point correctly, so there is nothing left to boost');
      break;
    }
  }
  return [stumps, alphas];
}

interface Input {
  plane: PlaneSpec;
  points: [number, number, number][];
  rounds: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('target', 'Misclassified');
  const plane = t.plane('data', input.plane);
  const points: number[] = [];
  const labels: number[] = [];
  for (const [x, y, label] of input.points) {
    const point = plane.add(x, y, String(points.length + 1));
    plane.group(point, label);
    points.push(point);
    labels.push(label === 1 ? 1 : -1);
  }
  const table = t.table(
    'weights',
    ['weight'],
    points.map((_, i) => String(i + 1)),
  );
  const chart = t.plot('error', ['weighted error', "vote's error"], 'round', 'error');
  const [stumps, alphas] = adaboost(plane, table, chart, t, points, labels, input.rounds);

  // The final classifier is the weighted vote; show which points it still gets wrong.
  const wrong: number[] = [];
  for (let i = 0; i < points.length; i++) {
    if ((score(stumps, alphas, plane.x(points[i]), plane.y(points[i])) > 0.0 ? 1 : -1) !== labels[i]) {
      wrong.push(points[i]);
    }
  }
  plane.markAll(points, 'idle');
  plane.markAll(wrong, 'target');
  t.set("vote's mistakes", wrong.length);
}
