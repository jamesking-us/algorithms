// The Lotka-Volterra equations: prey that breed and predators that eat them, integrated with RK4.
//
// With x prey and y predators, x' = alpha * x - beta * x * y (prey breed and are eaten) and
// y' = delta * x * y - gamma * y (predators grow by eating and die off). Neither population settles: plenty of prey
// feeds the predators, the predators eat the prey down, then starve, and the prey recover. In the phase plane of
// (x, y) every solution is a closed orbit round the equilibrium (gamma / delta, alpha / beta), because the quantity
// V = delta * x - gamma * ln x + beta * y - alpha * ln y never changes. Each step of the classical fourth-order
// Runge-Kutta method (RK4) samples the slope four times; Euler's method, shown for comparison, samples it once and
// spirals outwards.
import { fmath, type PlaneSpec, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

/** The four rates of the Lotka-Volterra equations. */
class Model {
  alpha: number;
  beta: number;
  gamma: number;
  delta: number;

  constructor(alpha: number, beta: number, gamma: number, delta: number) {
    this.alpha = alpha;
    this.beta = beta;
    this.gamma = gamma;
    this.delta = delta;
  }

  /** (x', y'): how fast prey and predators change. */
  slope(x: number, y: number): [number, number] {
    return [this.alpha * x - this.beta * x * y, this.delta * x * y - this.gamma * y];
  }

  /** V = delta * x - gamma * ln x + beta * y - alpha * ln y, the same all along an exact orbit. */
  conserved(x: number, y: number): number {
    return this.delta * x - this.gamma * fmath.log(x) + this.beta * y - this.alpha * fmath.log(y);
  }
}

/** One step along a weighted average of the slopes at the start, twice at the middle and at the end. */
function rk4Step(f: Model, x: number, y: number, h: number): [number, number] {
  const [kx1, ky1] = f.slope(x, y);
  const [kx2, ky2] = f.slope(x + (h / 2.0) * kx1, y + (h / 2.0) * ky1);
  const [kx3, ky3] = f.slope(x + (h / 2.0) * kx2, y + (h / 2.0) * ky2);
  const [kx4, ky4] = f.slope(x + h * kx3, y + h * ky3);
  return [x + (h / 6.0) * (kx1 + 2.0 * kx2 + 2.0 * kx3 + kx4), y + (h / 6.0) * (ky1 + 2.0 * ky2 + 2.0 * ky3 + ky4)];
}

/** Show V, which is only defined while both populations are positive. */
function showConserved(t: Tracer, name: string, f: Model, x: number, y: number): void {
  if (x > 0.0 && y > 0.0) {
    t.set(name, f.conserved(x, y));
  }
}

/** One step along the slope at the start. */
function eulerStep(f: Model, x: number, y: number, h: number): [number, number] {
  const [kx, ky] = f.slope(x, y);
  return [x + h * kx, y + h * ky];
}

/** Take `steps` steps of size h from (x, y), drawing the populations over time and the orbit in the phase plane.
 * With `euler`, also follow Euler's method from the same start. Returns where RK4 ends. */
function simulate(
  f: Model,
  x: number,
  y: number,
  h: number,
  steps: number,
  euler: boolean,
  plane: TracedPlane,
  chart: TracedPlot,
  t: Tracer,
): [number, number] {
  const now = plane.add(x, y, 'now');
  plane.path('RK4 orbit', [[x, y]], false, 'path');
  chart.add('prey', 0, x);
  chart.add('predators', 0, y);
  showConserved(t, 'V (RK4)', f, x, y);
  let ex = x;
  let ey = y;
  if (euler) {
    plane.path('Euler orbit', [[ex, ey]], false, 'pivot');
  }
  for (let step = 1; step <= steps; step++) {
    [x, y] = rk4Step(f, x, y, h);
    plane.extend('RK4 orbit', x, y);
    plane.move(now, x, y);
    chart.add('prey', step * h, x);
    chart.add('predators', step * h, y);
    showConserved(t, 'V (RK4)', f, x, y);
    if (euler) {
      [ex, ey] = eulerStep(f, ex, ey, h);
      plane.extend('Euler orbit', ex, ey);
      showConserved(t, 'V (Euler)', f, ex, ey);
    }
  }
  return [x, y];
}

interface Input {
  alpha: number;
  beta: number;
  gamma: number;
  delta: number;
  prey: number;
  predators: number;
  step: number;
  steps: number;
  euler: boolean;
  plane: PlaneSpec;
}

export function run(input: Input, t: Tracer): void {
  t.legend('path', 'RK4 orbit');
  t.legend('pivot', 'Euler orbit');
  const f = new Model(input.alpha, input.beta, input.gamma, input.delta);
  const plane = t.plane('phase plane', input.plane);
  plane.add(f.gamma / f.delta, f.alpha / f.beta, 'equilibrium', 'diamond');
  const chart = t.plot('populations', ['prey', 'predators'], 'time', 'population');
  t.set('h', input.step);
  simulate(f, input.prey, input.predators, input.step, input.steps, input.euler, plane, chart, t);
}
