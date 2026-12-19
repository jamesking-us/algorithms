// Softmax regression: one linear score per class, turned into probabilities, trained by gradient descent on cross-entropy.
import { fmath, type PlaneSpec, type TracedGrid, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

// The colour of group k on the plane is the colour of state COLOURS[k], so a region can match its points.
const COLOURS = ['tree', 'active', 'done', 'pivot'];

/** Each class's score w_x·x + w_y·y + b at a position. */
function scores(weights: number[][], x: number, y: number): number[] {
  return weights.map((w) => w[0] * x + w[1] * y + w[2]);
}

/** The softmax of the scores, shifted by the largest score so that no exponential overflows. */
function probabilities(weights: number[][], x: number, y: number): number[] {
  const z = scores(weights, x, y);
  const top = Math.max(...z);
  const p = z.map((score) => fmath.exp(score - top));
  let total = 0.0;
  for (const value of p) {
    total += value;
  }
  return p.map((value) => value / total);
}

/** The average of -log(probability given to the right class). */
function crossEntropy(weights: number[][], xs: number[], ys: number[], labels: number[]): number {
  let total = 0.0;
  for (let i = 0; i < xs.length; i++) {
    const z = scores(weights, xs[i], ys[i]);
    const top = Math.max(...z);
    let spread = 0.0;
    for (const score of z) {
      spread += fmath.exp(score - top);
    }
    // -log softmax, written as log-sum-exp minus the right score, so that it never asks for log(0).
    total += top + fmath.log(spread) - z[labels[i]];
  }
  return total / xs.length;
}

/** The class with the highest score; the earliest of several equal. */
function predict(weights: number[][], x: number, y: number): number {
  const z = scores(weights, x, y);
  let best = 0;
  for (let k = 1; k < z.length; k++) {
    if (z[k] > z[best]) {
      best = k;
    }
  }
  return best;
}

/** The part of a convex polygon where a·x + b·y + c >= 0 (one step of Sutherland-Hodgman). */
function clip(polygon: [number, number][], a: number, b: number, c: number): [number, number][] {
  const kept: [number, number][] = [];
  for (let k = 0; k < polygon.length; k++) {
    const [px, py] = polygon[k];
    const [qx, qy] = polygon[(k + 1) % polygon.length];
    const pSide = a * px + b * py + c;
    const qSide = a * qx + b * qy + c;
    if (pSide >= 0.0) {
      kept.push([px, py]);
    }
    if (pSide >= 0.0 !== qSide >= 0.0) {
      const share = pSide / (pSide - qSide);
      kept.push([px + share * (qx - px), py + share * (qy - py)]);
    }
  }
  return kept;
}

/** Where class k scores at least as high as every other class: the plane cut by one line per rival. */
function region(plane: TracedPlane, weights: number[][], k: number): [number, number][] {
  let polygon: [number, number][] = [
    [plane.xMin(), plane.yMin()],
    [plane.xMax(), plane.yMin()],
    [plane.xMax(), plane.yMax()],
    [plane.xMin(), plane.yMax()],
  ];
  for (let j = 0; j < weights.length; j++) {
    if (j !== k && polygon.length > 0) {
      polygon = clip(polygon, weights[k][0] - weights[j][0], weights[k][1] - weights[j][1], weights[k][2] - weights[j][2]);
    }
  }
  return polygon.length >= 3 ? polygon : [];
}

/** Start with every score zero and take one step downhill per epoch. Return the weights, one row per class. */
function softmaxRegression(
  plane: TracedPlane,
  table: TracedGrid,
  chart: TracedPlot,
  t: Tracer,
  xs: number[],
  ys: number[],
  labels: number[],
  classes: number,
  rate: number,
  epochs: number,
  every: number,
): number[][] {
  const n = xs.length;
  const weights: number[][] = [];
  for (let k = 0; k < classes; k++) {
    weights.push([0.0, 0.0, 0.0]);
  }
  for (let epoch = 1; epoch <= epochs; epoch++) {
    chart.add('loss', epoch - 1, crossEntropy(weights, xs, ys, labels));
    // The slope for class k: each point pulls by (probability of k) - (1 if k is its class else 0).
    const slopes: number[][] = [];
    for (let k = 0; k < classes; k++) {
      slopes.push([0.0, 0.0, 0.0]);
    }
    for (let i = 0; i < n; i++) {
      const p = probabilities(weights, xs[i], ys[i]);
      for (let k = 0; k < classes; k++) {
        const error = p[k] - (labels[i] === k ? 1.0 : 0.0);
        slopes[k][0] += error * xs[i];
        slopes[k][1] += error * ys[i];
        slopes[k][2] += error;
      }
    }
    for (let k = 0; k < classes; k++) {
      for (let m = 0; m < 3; m++) {
        weights[k][m] -= (rate * slopes[k][m]) / n;
      }
    }

    if (epoch % every === 0 || epoch === epochs) {
      t.set('epoch', epoch);
      for (let k = 0; k < classes; k++) {
        for (let m = 0; m < 3; m++) {
          table.setReal(k, m, weights[k][m]);
        }
        plane.path('class ' + String(k + 1), region(plane, weights, k), true, COLOURS[k]);
      }
      let wrong = 0;
      for (let i = 0; i < n; i++) {
        if (predict(weights, xs[i], ys[i]) !== labels[i]) {
          wrong += 1;
        }
      }
      t.set('mistakes', wrong);
    }
  }
  chart.add('loss', epochs, crossEntropy(weights, xs, ys, labels));
  return weights;
}

interface Input {
  plane: PlaneSpec;
  points: [number, number, number][];
  learning_rate: number;
  epochs: number;
  every: number;
}

export function run(input: Input, t: Tracer): void {
  let classes = 0;
  for (const [, , label] of input.points) {
    classes = Math.max(classes, label + 1);
  }
  for (let k = 0; k < classes; k++) {
    t.legend(COLOURS[k], 'Class ' + String(k + 1));
  }
  const plane = t.plane('data', input.plane);
  const xs: number[] = [];
  const ys: number[] = [];
  const labels: number[] = [];
  for (const [x, y, label] of input.points) {
    const point = plane.add(x, y);
    plane.group(point, label);
    xs.push(x);
    ys.push(y);
    labels.push(label);
  }
  const classNames: string[] = [];
  for (let k = 0; k < classes; k++) {
    classNames.push('class ' + String(k + 1));
  }
  const table = t.table('weights', classNames, ['w_x', 'w_y', 'b']);
  const chart = t.plot('loss', ['loss'], 'epoch', 'cross-entropy');
  softmaxRegression(plane, table, chart, t, xs, ys, labels, classes, input.learning_rate, input.epochs, input.every);
}
