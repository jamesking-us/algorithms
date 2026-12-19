// BFGS: a quasi-Newton method that learns the curvature of the function from its own steps.
//
// Keep a matrix H that stands in for the inverse of the Hessian, starting from the identity.
// Each iteration steps along p = −H·g with a backtracking line search, and then corrects H so
// that it maps the change in gradient y back to the step s just taken (H·y = s). No second
// derivative is ever computed, yet near the minimum the steps become Newton steps.
import { fmath, type PlaneSpec, type TracedGrid, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

const LN10 = 2.302585092994046;
const ARMIJO = 1e-4; // the share of the predicted drop a step must achieve
const MAX_HALVINGS = 40;

// A surface is [valley, bend]: f = (x − 1)² + valley·(y − bend·x²)².
// With bend 1 and valley 100 it is Rosenbrock's banana; with bend 0 a stretched bowl.
type Surface = number[];

/** The function to minimise. Its minimum is 0, at (1, bend). */
function value(s: Surface, x: number, y: number): number {
  const [valley, bend] = s;
  const r = y - bend * x * x;
  return (x - 1.0) * (x - 1.0) + valley * r * r;
}

function gradient(s: Surface, x: number, y: number): number[] {
  const [valley, bend] = s;
  const r = y - bend * x * x;
  return [2.0 * (x - 1.0) - 4.0 * valley * bend * x * r, 2.0 * valley * r];
}

/** Halve the step length from 1 until f drops by at least a small share of what the slope promises. */
function lineSearch(s: Surface, x: number[], g: number[], p: number[]): number {
  const here = value(s, x[0], x[1]);
  const slope = g[0] * p[0] + g[1] * p[1]; // negative along a downhill direction
  let alpha = 1.0;
  for (let i = 0; i < MAX_HALVINGS; i++) {
    if (value(s, x[0] + alpha * p[0], x[1] + alpha * p[1]) <= here + ARMIJO * alpha * slope) {
      break;
    }
    alpha = alpha / 2.0;
  }
  return alpha;
}

/** log₁₀ of the length of the gradient, from its square. */
function slopeDigits(g: number[]): number {
  const gg = Math.max(g[0] * g[0] + g[1] * g[1], 1e-32);
  return fmath.log(gg) / (2.0 * LN10);
}

/**
 * The BFGS update of the inverse Hessian, in place: H ← (I − ρ·s·yᵀ)·H·(I − ρ·y·sᵀ) + ρ·s·sᵀ, ρ = 1 / (yᵀs).
 *
 * Written out for a symmetric H with v = H·y, this is
 * H ← H + (yᵀs + yᵀv)·s·sᵀ / (yᵀs)² − (v·sᵀ + s·vᵀ) / (yᵀs).
 * It is skipped, returning false, when yᵀs is not positive: the update would spoil H.
 */
function update(h: number[][], s: number[], y: number[]): boolean {
  const sy = s[0] * y[0] + s[1] * y[1];
  if (sy <= 0.0) {
    return false;
  }
  const v = [h[0][0] * y[0] + h[0][1] * y[1], h[1][0] * y[0] + h[1][1] * y[1]];
  const yv = y[0] * v[0] + y[1] * v[1];
  const grow = (sy + yv) / (sy * sy);
  for (let i = 0; i < 2; i++) {
    for (let j = 0; j < 2; j++) {
      h[i][j] = h[i][j] + grow * s[i] * s[j] - (v[i] * s[j] + s[i] * v[j]) / sy;
    }
  }
  return true;
}

/** BFGS and steepest descent (with the same line search) from one start, a step each in turn. */
export function race(
  plane: TracedPlane, table: TracedGrid, chart: TracedPlot, t: Tracer, s: Surface, start: number[],
  tolerance: number, maxSteps: number,
): number[] {
  const limit = tolerance * tolerance;
  let x = [...start];
  let g = gradient(s, x[0], x[1]);
  const h = [[1.0, 0.0], [0.0, 1.0]];
  const bfgs = plane.add(x[0], x[1], 'BFGS');
  plane.path('BFGS trail', [[x[0], x[1]]], false, 'path');
  chart.add('BFGS', 0, slopeDigits(g));
  for (let i = 0; i < 2; i++) {
    for (let j = 0; j < 2; j++) {
      table.setReal(i, j, h[i][j]);
    }
  }

  let sd = [...start];
  let sdG = [...g];
  const descent = plane.add(sd[0], sd[1], 'steepest descent');
  plane.path('descent trail', [[sd[0], sd[1]]], false, 'visited');
  chart.add('steepest descent', 0, slopeDigits(sdG));

  let bfgsRunning = g[0] * g[0] + g[1] * g[1] >= limit;
  let descentRunning = bfgsRunning;
  for (let step = 1; step <= maxSteps; step++) {
    if (!bfgsRunning && !descentRunning) {
      break;
    }
    if (bfgsRunning) {
      const p = [-(h[0][0] * g[0] + h[0][1] * g[1]), -(h[1][0] * g[0] + h[1][1] * g[1])];
      const alpha = lineSearch(s, x, g, p);
      const stepS = [alpha * p[0], alpha * p[1]];
      x = [x[0] + stepS[0], x[1] + stepS[1]];
      const newG = gradient(s, x[0], x[1]);
      const changeY = [newG[0] - g[0], newG[1] - g[1]];
      g = newG;
      plane.move(bfgs, x[0], x[1]);
      plane.extend('BFGS trail', x[0], x[1]);
      table.setReal(2, 0, stepS[0]);
      table.setReal(2, 1, stepS[1]);
      table.setReal(3, 0, changeY[0]);
      table.setReal(3, 1, changeY[1]);
      if (update(h, stepS, changeY)) {
        for (let i = 0; i < 2; i++) {
          for (let j = 0; j < 2; j++) {
            table.setReal(i, j, h[i][j]);
          }
        }
      } else {
        t.note('yᵀs is not positive: keep H as it is');
      }
      chart.add('BFGS', step, slopeDigits(g));
      if (g[0] * g[0] + g[1] * g[1] < limit) {
        bfgsRunning = false;
        plane.mark(bfgs, 'done');
        t.set('BFGS stopped after', step);
      }
    }
    if (descentRunning) {
      const p = [-sdG[0], -sdG[1]];
      const alpha = lineSearch(s, sd, sdG, p);
      sd = [sd[0] + alpha * p[0], sd[1] + alpha * p[1]];
      sdG = gradient(s, sd[0], sd[1]);
      plane.move(descent, sd[0], sd[1]);
      plane.extend('descent trail', sd[0], sd[1]);
      chart.add('steepest descent', step, slopeDigits(sdG));
      if (sdG[0] * sdG[0] + sdG[1] * sdG[1] < limit) {
        descentRunning = false;
        plane.mark(descent, 'done');
        t.set('steepest descent stopped after', step);
      }
    }
  }

  if (bfgsRunning || descentRunning) {
    t.note(`Reached the steps limit, ${maxSteps}`);
  }
  return x;
}

interface Input {
  surface: Surface;
  plane: PlaneSpec;
  start: number[];
  tolerance: number;
  max_steps: number;
}

export function run(input: Input, t: Tracer): void {
  const s = input.surface;
  const plane = t.plane('landscape', input.plane);
  plane.setField(41, 41, (x, y) => fmath.log(1.0 + value(s, x, y)));
  const answer = plane.add(1.0, s[1], 'minimum', 'diamond');
  plane.mark(answer, 'target');
  t.legend('path', 'BFGS');
  t.legend('visited', 'Steepest descent');
  t.note('The colours show log(1 + f); the diamond is the minimum');
  const table = t.table('BFGS', ['H row 1', 'H row 2', 'step s', 'gradient change y'], ['x', 'y']);
  const chart = t.plot('slope', ['steepest descent', 'BFGS'], 'step', 'log₁₀ of the slope');
  race(plane, table, chart, t, s, input.start, input.tolerance, input.max_steps);
}
