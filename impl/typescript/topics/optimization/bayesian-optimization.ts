// Bayesian optimization: look for the highest point of a function that is expensive to evaluate. Fit a
// Gaussian process to the points tried so far, which gives a mean and an uncertainty everywhere; evaluate
// next where mean plus a multiple of the uncertainty is highest; repeat.
import { fmath, type PlaneSpec, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

/**
 * Newton's method, written out so that every language computes the same digits: start above the
 * root and step down until the steps stop getting smaller.
 */
function squareRoot(x: number): number {
  if (x <= 0.0) {
    return 0.0;
  }
  let root = x > 1.0 ? x : 1.0;
  while (true) {
    const closer = 0.5 * (root + x / root);
    if (closer >= root) {
      return root;
    }
    root = closer;
  }
}

/** The function being optimised: a sum of bell-shaped bumps, each given as centre, width and height. */
function objective(bumps: number[][], x: number): number {
  let total = 0.0;
  for (const [centre, width, height] of bumps) {
    const z = (x - centre) / width;
    total += height * fmath.exp(-z * z);
  }
  return total;
}

/**
 * How strongly the values at two points are expected to agree: signal^2 when they coincide, falling
 * off with distance on the scale of `length`.
 */
function kernel(a: number, b: number, length: number, signal: number): number {
  const d = (a - b) / length;
  return signal * signal * fmath.exp(-0.5 * d * d);
}

/** The lower triangle L with L times its transpose equal to a symmetric positive definite matrix. */
function cholesky(matrix: number[][]): number[][] {
  const n = matrix.length;
  const lower = matrix.map(() => new Array<number>(n).fill(0.0));
  for (let i = 0; i < n; i++) {
    for (let j = 0; j <= i; j++) {
      let total = matrix[i][j];
      for (let k = 0; k < j; k++) {
        total -= lower[i][k] * lower[j][k];
      }
      if (i === j) {
        lower[i][j] = squareRoot(total);
      } else {
        lower[i][j] = total / lower[j][j];
      }
    }
  }
  return lower;
}

/** Solve L y = b from the top row down. */
function solveLower(lower: number[][], b: number[]): number[] {
  const y = new Array<number>(b.length).fill(0.0);
  for (let i = 0; i < b.length; i++) {
    let total = b[i];
    for (let k = 0; k < i; k++) {
      total -= lower[i][k] * y[k];
    }
    y[i] = total / lower[i][i];
  }
  return y;
}

/** Solve L^T x = y from the bottom row up. */
function solveUpper(lower: number[][], y: number[]): number[] {
  const n = y.length;
  const x = new Array<number>(n).fill(0.0);
  for (let i = n - 1; i >= 0; i--) {
    let total = y[i];
    for (let k = i + 1; k < n; k++) {
      total -= lower[k][i] * x[k];
    }
    x[i] = total / lower[i][i];
  }
  return x;
}

/**
 * A Gaussian process fitted to the evaluations so far: a cheap stand-in for the expensive function
 * that says, for any x, what the value probably is and how unsure that guess is.
 */
class Surrogate {
  xs: number[];
  length: number;
  signal: number;
  lower: number[][];
  weights: number[];

  constructor(xs: number[], ys: number[], length: number, signal: number, jitter: number) {
    this.xs = [...xs];
    this.length = length;
    this.signal = signal;
    const matrix = xs.map((a) => xs.map((b) => kernel(a, b, length, signal)));
    for (let i = 0; i < xs.length; i++) {
      matrix[i][i] += jitter; // keeps the matrix safely positive definite
    }
    this.lower = cholesky(matrix);
    this.weights = solveUpper(this.lower, solveLower(this.lower, ys)); // K^-1 y
  }

  /** The mean and the standard deviation of the value at x, given the evaluations. */
  predict(x: number): [number, number] {
    const near = this.xs.map((other) => kernel(x, other, this.length, this.signal));
    let mean = 0.0;
    for (let i = 0; i < near.length; i++) {
      mean += near[i] * this.weights[i];
    }
    const v = solveLower(this.lower, near);
    let variance = this.signal * this.signal;
    for (const value of v) {
      variance -= value * value;
    }
    return [mean, squareRoot(variance)];
  }
}

/** A number to two decimal places. */
function twoPlaces(value: number): string {
  const hundredths = value >= 0.0 ? Math.trunc(value * 100.0 + 0.5) : Math.trunc(-value * 100.0 + 0.5);
  const sign = value < 0.0 && hundredths > 0 ? '-' : '';
  return `${sign}${Math.floor(hundredths / 100)}.${Math.floor(hundredths / 10) % 10}${hundredths % 10}`;
}

/** The evaluations paid for so far, and the best of them. */
class Search {
  bumps: number[][];
  candidates: number[];
  plane: TracedPlane;
  t: Tracer;
  chart: TracedPlot;
  tried: boolean[];
  xs: number[] = [];
  ys: number[] = [];
  bestPoint = -1;
  bestX = 0.0;
  bestY = 0.0;

  constructor(bumps: number[][], candidates: number[], plane: TracedPlane, t: Tracer) {
    this.bumps = bumps;
    this.candidates = candidates;
    this.plane = plane;
    this.t = t;
    this.chart = t.plot('progress', ['best value found'], 'evaluations', 'value');
    this.tried = new Array<boolean>(candidates.length).fill(false);
  }

  /** Pay for one evaluation of the function, at candidate k. */
  evaluate(k: number): void {
    const value = objective(this.bumps, this.candidates[k]);
    this.tried[k] = true;
    this.xs.push(this.candidates[k]);
    this.ys.push(value);
    const point = this.plane.add(this.candidates[k], value);
    this.plane.probe(point);
    this.plane.mark(point, 'done');
    if (this.bestPoint === -1 || value > this.bestY) {
      if (this.bestPoint !== -1) {
        this.plane.mark(this.bestPoint, 'done');
      }
      this.plane.mark(point, 'target');
      [this.bestPoint, this.bestX, this.bestY] = [point, this.candidates[k], value];
    }
    this.t.set('evaluations', this.xs.length);
    this.chart.add('best value found', this.xs.length, this.bestY);
  }
}

/**
 * Evaluate the candidates in `startAt`, then choose each next one by the upper confidence bound,
 * up to `evaluations` in all. Candidates are `grid` evenly spaced values of x across the plane.
 * Returns the best x found, its value and the number of evaluations made.
 */
export function optimize(bumps: number[][], startAt: number[], grid: number, evaluations: number, length: number,
  signal: number, jitter: number, exploration: number, plane: TracedPlane,
  t: Tracer): [number, number, number] {
  const candidates: number[] = [];
  for (let k = 0; k < grid; k++) {
    candidates.push(plane.xMin() + (plane.xMax() - plane.xMin()) * k / (grid - 1));
  }
  plane.path('hidden function', candidates.map((x) => [x, objective(bumps, x)]), false, 'rejected');
  const search = new Search(bumps, candidates, plane, t);
  for (const k of startAt) {
    search.evaluate(k);
  }
  while (search.xs.length < evaluations && search.xs.length < grid) {
    const surrogate = new Surrogate(search.xs, search.ys, length, signal, jitter);
    const meanLine: [number, number][] = [];
    const upperLine: [number, number][] = [];
    const lowerLine: [number, number][] = [];
    let choice = -1;
    let choiceBound = 0.0;
    for (let k = 0; k < grid; k++) {
      const [mean, deviation] = surrogate.predict(candidates[k]);
      const bound = mean + exploration * deviation;
      meanLine.push([candidates[k], mean]);
      upperLine.push([candidates[k], bound]);
      lowerLine.push([candidates[k], mean - exploration * deviation]);
      if (!search.tried[k] && (choice === -1 || bound > choiceBound)) {
        choice = k;
        choiceBound = bound;
      }
    }
    plane.path('mean', meanLine, false, 'path');
    plane.path('upper bound', upperLine, false, 'visited');
    plane.path('lower bound', lowerLine, false, 'visited');
    search.evaluate(choice);
  }
  return [search.bestX, search.bestY, search.xs.length];
}

interface Input {
  plane: PlaneSpec;
  bumps: number[][];
  grid: number;
  start_at: number[];
  evaluations: number;
  length: number;
  signal: number;
  jitter: number;
  exploration: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('rejected', 'Hidden function');
  t.legend('path', 'Surrogate mean');
  t.legend('visited', 'Mean plus and minus the weighted uncertainty');
  t.legend('done', 'Evaluated');
  t.legend('target', 'Best so far');
  const plane = t.plane('search', input.plane);
  const bumps = input.bumps;
  const grid = input.grid;
  const [bestX, bestY, used] = optimize(bumps, input.start_at, grid, input.evaluations, input.length,
    input.signal, input.jitter, input.exploration, plane, t);
  // For the note only: the true best candidate, by evaluating all of them, which the search cannot afford.
  let topX = plane.xMin();
  let topY = objective(bumps, topX);
  for (let k = 1; k < grid; k++) {
    const x = plane.xMin() + (plane.xMax() - plane.xMin()) * k / (grid - 1);
    if (objective(bumps, x) > topY) {
      topX = x;
      topY = objective(bumps, x);
    }
  }
  t.note(`Best found in ${used} evaluations: f(${twoPlaces(bestX)}) = ${twoPlaces(bestY)}. `
    + `The highest of all ${grid} candidates is f(${twoPlaces(topX)}) = ${twoPlaces(topY)}`);
}
