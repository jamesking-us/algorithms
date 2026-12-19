// Runge-Kutta methods: follow the solution of y′ = f(t, y) in steps of size h, comparing Euler's method with RK4.
//
// Euler's method moves along the slope at the start of each step. The classical fourth-order Runge-Kutta
// method (RK4) measures the slope four times, at the start, twice at the middle and at the end, and moves
// along a weighted average of them. Halving h divides Euler's error by about 2 and RK4's by about 16.
import { fmath, type PlaneSpec, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

/** y′ = r·y (exponential growth or decay), or y′ = r·y·(1 − y) (logistic growth). */
class Equation {
  kind: string;
  rate: number;
  t0: number;
  y0: number;

  constructor(kind: string, rate: number, t0: number, y0: number) {
    this.kind = kind;
    this.rate = rate;
    this.t0 = t0;
    this.y0 = y0;
  }

  slope(_t: number, y: number): number {
    if (this.kind === 'logistic') {
      return this.rate * y * (1.0 - y);
    }
    return this.rate * y;
  }

  /** The true solution through (t0, y0), worked out on paper, for measuring the error. */
  exact(t: number): number {
    const growth = fmath.exp(this.rate * (t - this.t0));
    if (this.kind === 'logistic') {
      return this.y0 * growth / (1.0 - this.y0 + this.y0 * growth);
    }
    return this.y0 * growth;
  }
}

/** One step along the slope at the start. */
function eulerStep(f: Equation, t: number, y: number, h: number): number {
  return y + h * f.slope(t, y);
}

/** One step along a weighted average of four slopes, each drawn as a short line where it was measured. */
function rk4Step(f: Equation, t: number, y: number, h: number, plane: TracedPlane): number {
  const half = h / 2.0;
  const k1 = f.slope(t, y);
  plane.path('slope k1', slopeMark(t, y, k1, h), false, 'active');
  const k2 = f.slope(t + half, y + half * k1);
  plane.path('slope k2', slopeMark(t + half, y + half * k1, k2, h), false, 'active');
  const k3 = f.slope(t + half, y + half * k2);
  plane.path('slope k3', slopeMark(t + half, y + half * k2, k3, h), false, 'active');
  const k4 = f.slope(t + h, y + h * k3);
  plane.path('slope k4', slopeMark(t + h, y + h * k3, k4, h), false, 'active');
  return y + h * (k1 + 2.0 * k2 + 2.0 * k3 + k4) / 6.0;
}

/** A short line through (t, y) with the given slope, a quarter of a step to either side. */
function slopeMark(t: number, y: number, slope: number, h: number): [number, number][] {
  const reach = h / 4.0;
  return [[t - reach, y - reach * slope], [t + reach, y + reach * slope]];
}

/** log10 of the error, so that each step down the chart is one more correct digit. Zero counts as 1e-16. */
function logError(estimate: number, exact: number): number {
  return fmath.log(Math.max(Math.abs(estimate - exact), 1e-16)) / fmath.log(10.0);
}

/** Take `steps` steps of size h with both methods side by side. Return where each ends. */
function solve(f: Equation, h: number, steps: number, plane: TracedPlane, chart: TracedPlot, t: Tracer): [number, number] {
  let byEuler = f.y0;
  let byRk4 = f.y0;
  plane.path('Euler path', [[f.t0, byEuler]], false, 'rejected');
  plane.path('RK4 path', [[f.t0, byRk4]], false, 'path');
  for (let step = 1; step <= steps; step++) {
    const start = f.t0 + (step - 1) * h; // from t0 each time, so that rounding does not pile up
    byEuler = eulerStep(f, start, byEuler, h);
    plane.extend('Euler path', start + h, byEuler);
    byRk4 = rk4Step(f, start, byRk4, h, plane);
    plane.extend('RK4 path', start + h, byRk4);
    const exact = f.exact(f.t0 + step * h);
    t.set('t', f.t0 + step * h);
    t.set('Euler', byEuler);
    t.set('RK4', byRk4);
    t.set('exact', exact);
    chart.add('Euler', f.t0 + step * h, logError(byEuler, exact));
    chart.add('RK4', f.t0 + step * h, logError(byRk4, exact));
  }
  for (const name of ['slope k1', 'slope k2', 'slope k3', 'slope k4']) {
    plane.path(name, []);
  }
  return [byEuler, byRk4];
}

interface Input {
  equation: string;
  rate: number;
  t0: number;
  y0: number;
  step: number;
  steps: number;
  plane: PlaneSpec;
}

export function run(input: Input, t: Tracer): void {
  t.legend('rejected', 'Euler');
  t.legend('path', 'RK4');
  t.legend('active', "RK4's four slopes");
  const f = new Equation(input.equation, input.rate, input.t0, input.y0);
  const h = input.step;
  const steps = input.steps;
  const plane = t.plane('solution', input.plane);
  const samples = 64;
  const curve: [number, number][] = [];
  for (let k = 0; k <= samples; k++) {
    const time = f.t0 + steps * h * k / samples;
    curve.push([time, f.exact(time)]);
  }
  plane.path('exact solution', curve);
  const chart = t.plot('errors', ['Euler', 'RK4'], 't', 'log10 error');
  solve(f, h, steps, plane, chart, t);
}
