// Logistic regression: learn a line between two classes, and how sure to be, by gradient descent on log loss.
import { fmath, type PlaneSpec, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

/** The average of -log(probability the model gave to the right class). */
function logLoss(xs: number[], ys: number[], labels: number[], w1: number, w2: number, b: number): number {
  let total = 0.0;
  for (let i = 0; i < xs.length; i++) {
    const z = w1 * xs[i] + w2 * ys[i] + b;
    const margin = labels[i] === 1 ? z : -z;
    // -log(sigmoid(margin)), written so that a confident wrong answer cannot ask for log(0).
    total += fmath.log(1.0 + fmath.exp(-margin));
  }
  return total / xs.length;
}

/** How many points are on the wrong side of the line where the probability is one half. */
function mistakes(xs: number[], ys: number[], labels: number[], w1: number, w2: number, b: number): number {
  let wrong = 0;
  for (let i = 0; i < xs.length; i++) {
    const predicted = w1 * xs[i] + w2 * ys[i] + b > 0.0 ? 1 : 0;
    if (predicted !== labels[i]) {
      wrong += 1;
    }
  }
  return wrong;
}

/** Two points on the line w1·x + w2·y + b = 0, on opposite edges of the plane. None if there is no line. */
function boundary(plane: TracedPlane, w1: number, w2: number, b: number): [number, number][] {
  if (w1 === 0.0 && w2 === 0.0) {
    return [];
  }
  if (Math.abs(w2) >= Math.abs(w1)) {
    // closer to horizontal: one end on the left edge, one on the right
    return [
      [plane.xMin(), -(w1 * plane.xMin() + b) / w2],
      [plane.xMax(), -(w1 * plane.xMax() + b) / w2],
    ];
  }
  return [
    [-(w2 * plane.yMin() + b) / w1, plane.yMin()],
    [-(w2 * plane.yMax() + b) / w1, plane.yMax()],
  ];
}

/** Start with no line and take one step downhill on the loss per epoch. Return w1, w2 and b. */
function logisticRegression(
  plane: TracedPlane,
  chart: TracedPlot,
  t: Tracer,
  xs: number[],
  ys: number[],
  labels: number[],
  rate: number,
  epochs: number,
): [number, number, number] {
  let w1 = 0.0;
  let w2 = 0.0;
  let b = 0.0;
  let wrong = mistakes(xs, ys, labels, w1, w2, b);
  t.set('mistakes', wrong);
  chart.add('loss', 0, logLoss(xs, ys, labels, w1, w2, b));
  for (let epoch = 1; epoch <= epochs; epoch++) {
    // The slope of the loss: each point pulls in proportion to how wrong its probability is.
    let slope1 = 0.0;
    let slope2 = 0.0;
    let slopeB = 0.0;
    for (let i = 0; i < xs.length; i++) {
      const error = fmath.sigmoid(w1 * xs[i] + w2 * ys[i] + b) - labels[i];
      slope1 += error * xs[i];
      slope2 += error * ys[i];
      slopeB += error;
    }
    w1 -= (rate * slope1) / xs.length;
    w2 -= (rate * slope2) / xs.length;
    b -= (rate * slopeB) / xs.length;
    plane.path('boundary', boundary(plane, w1, w2, b));
    const stillWrong = mistakes(xs, ys, labels, w1, w2, b);
    if (stillWrong !== wrong) {
      wrong = stillWrong;
      t.set('mistakes', wrong);
    }
    chart.add('loss', epoch, logLoss(xs, ys, labels, w1, w2, b));
  }
  return [w1, w2, b];
}

interface Input {
  plane: PlaneSpec;
  points: [number, number, number][];
  learning_rate: number;
  epochs: number;
}

export function run(input: Input, t: Tracer): void {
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
  const chart = t.plot('loss', ['loss'], 'epoch', 'log loss');
  logisticRegression(plane, chart, t, xs, ys, labels, input.learning_rate, input.epochs);
}
