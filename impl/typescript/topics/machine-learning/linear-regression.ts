// Linear regression: fit the line y = w·x + b to points by gradient descent on the mean squared error.
import type { PlaneSpec, TracedPlane, TracedPlot, Tracer } from '#algoviz';

/** The average of the squared vertical distances from the points to the line. */
function meanSquaredError(xs: number[], ys: number[], w: number, b: number): number {
  let total = 0.0;
  for (let i = 0; i < xs.length; i++) {
    const residual = w * xs[i] + b - ys[i];
    total += residual * residual;
  }
  return total / xs.length;
}

/** How fast the error grows as w grows, and as b grows. */
function gradient(xs: number[], ys: number[], w: number, b: number): [number, number] {
  let sumW = 0.0;
  let sumB = 0.0;
  for (let i = 0; i < xs.length; i++) {
    const residual = w * xs[i] + b - ys[i];
    sumW += residual * xs[i];
    sumB += residual;
  }
  return [(2.0 * sumW) / xs.length, (2.0 * sumB) / xs.length];
}

/** The least-squares line worked out directly: w = covariance(x, y) / variance(x). */
function closedForm(xs: number[], ys: number[]): [number, number] {
  let sumX = 0.0;
  let sumY = 0.0;
  for (let i = 0; i < xs.length; i++) {
    sumX += xs[i];
    sumY += ys[i];
  }
  const meanX = sumX / xs.length;
  const meanY = sumY / xs.length;
  if (Math.min(...xs) === Math.max(...xs)) {
    return [0.0, meanY]; // every x is the same: no slope can be measured, so take the flat line
  }
  let covariance = 0.0;
  let variance = 0.0;
  for (let i = 0; i < xs.length; i++) {
    covariance += (xs[i] - meanX) * (ys[i] - meanY);
    variance += (xs[i] - meanX) * (xs[i] - meanX);
  }
  const w = covariance / variance;
  return [w, meanY - w * meanX];
}

/** The two ends of y = w·x + b at the left and right edges of the plane. */
function line(plane: TracedPlane, w: number, b: number): [number, number][] {
  return [
    [plane.xMin(), w * plane.xMin() + b],
    [plane.xMax(), w * plane.xMax() + b],
  ];
}

/** Start from a flat line and take `steps` steps downhill on the error. Return w and b. */
function linearRegression(
  plane: TracedPlane,
  chart: TracedPlot,
  t: Tracer,
  xs: number[],
  ys: number[],
  rate: number,
  steps: number,
): [number, number] {
  let w = 0.0;
  let b = 0.0;
  plane.path('fit', line(plane, w, b));
  chart.add('error', 0, meanSquaredError(xs, ys, w, b));
  for (let step = 1; step <= steps; step++) {
    const [slopeW, slopeB] = gradient(xs, ys, w, b);
    w -= rate * slopeW;
    b -= rate * slopeB;
    plane.path('fit', line(plane, w, b));
    t.set('w', w);
    t.set('b', b);
    chart.add('error', step, meanSquaredError(xs, ys, w, b));
  }
  return [w, b];
}

interface Input {
  plane: PlaneSpec;
  points: [number, number][];
  learning_rate: number;
  steps: number;
  compare: boolean;
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('data', input.plane);
  const xs = input.points.map(([x]) => x);
  const ys = input.points.map(([, y]) => y);
  for (let i = 0; i < xs.length; i++) {
    plane.add(xs[i], ys[i]);
  }
  const chart = t.plot('error', ['error'], 'step', 'mean squared error');
  linearRegression(plane, chart, t, xs, ys, input.learning_rate, input.steps);
  if (input.compare) {
    const [exactW, exactB] = closedForm(xs, ys);
    plane.path('exact', line(plane, exactW, exactB), false, 'path');
    t.set('exact w', exactW);
    t.set('exact b', exactB);
    t.note('The exact line is the least-squares answer worked out directly: compare its w and b with the fit');
  }
}
