// Newton's method for minimization: model the function by its quadratic bowl and jump to the bottom.
//
// At each point take the gradient g and the Hessian H (the second derivatives) and solve
// H·d = −g for the step d. Near a minimum this squares the error at every step. Where H is not
// positive definite the bowl is a saddle or a cap and the jump goes the wrong way; the damped
// version then adds a multiple of the identity to H, and halves the step until f goes down.
import { fmath, type PlaneSpec, type TracedGrid, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

const LN10 = 2.302585092994046;
const MAX_HALVINGS = 30;

// A surface is [well, pull, valley, bend]:
// f = well·(x² − 1)² + pull·(x − 1)² + valley·(y − bend·x²)²
// a double well in x, a pull towards x = 1, and a valley along the curve y = bend·x².
type Surface = number[];

/** The function to minimise. Lower is better. */
function value(s: Surface, x: number, y: number): number {
  const [well, pull, valley, bend] = s;
  const w = x * x - 1.0;
  const r = y - bend * x * x;
  return well * w * w + pull * (x - 1.0) * (x - 1.0) + valley * r * r;
}

/** The first derivatives: which way and how steeply f rises. */
function gradient(s: Surface, x: number, y: number): [number, number] {
  const [well, pull, valley, bend] = s;
  const r = y - bend * x * x;
  const gx = 4.0 * well * x * (x * x - 1.0) + 2.0 * pull * (x - 1.0) - 4.0 * valley * bend * x * r;
  const gy = 2.0 * valley * r;
  return [gx, gy];
}

/** The second derivatives (hxx, hxy, hyy): how the slope itself changes. H is symmetric. */
function hessian(s: Surface, x: number, y: number): [number, number, number] {
  const [well, pull, valley, bend] = s;
  const r = y - bend * x * x;
  const hxx = well * (12.0 * x * x - 4.0) + 2.0 * pull - 4.0 * valley * bend * r + 8.0 * valley * bend * bend * x * x;
  const hxy = -4.0 * valley * bend * x;
  const hyy = 2.0 * valley;
  return [hxx, hxy, hyy];
}

/** What the quadratic model looks like, from the signs of det H and hxx. */
function shape(hxx: number, hxy: number, hyy: number): string {
  const det = hxx * hyy - hxy * hxy;
  if (det > 0) {
    return hxx > 0 ? 'positive definite: a bowl' : 'negative definite: a cap';
  }
  return det < 0 ? 'indefinite: a saddle' : 'singular: a trough';
}

/** log₁₀ of the length of the gradient, from its square, so that no square root is needed. */
function slopeDigits(gx: number, gy: number): number {
  const gg = Math.max(gx * gx + gy * gy, 1e-32);
  return fmath.log(gg) / (2.0 * LN10);
}

function clamp(v: number, low: number, high: number): number {
  return Math.min(Math.max(v, low), high);
}

function show(table: TracedGrid, row: number, a: number, b: number): void {
  table.setReal(row, 0, a);
  table.setReal(row, 1, b);
}

/** Newton's method and gradient descent from the same start, a step each in turn. Returns Newton's point. */
export function race(
  plane: TracedPlane, table: TracedGrid, chart: TracedPlot, t: Tracer, s: Surface, start: number[],
  damped: boolean, rate: number, tolerance: number, maxSteps: number,
): [number, number] {
  const limit = tolerance * tolerance; // compare squared lengths, so no square root is needed
  let [x, y] = start;
  const newton = plane.add(x, y, 'Newton');
  plane.path('Newton trail', [[x, y]], false, 'path');
  let [gdX, gdY] = start;
  const descent = plane.add(gdX, gdY, 'gradient descent');
  plane.path('descent trail', [[gdX, gdY]], false, 'visited');
  let [gx, gy] = gradient(s, x, y);
  chart.add('Newton', 0, slopeDigits(gx, gy));
  chart.add('gradient descent', 0, slopeDigits(gx, gy));
  let newtonRunning = gx * gx + gy * gy >= limit;
  let descentRunning = newtonRunning;

  for (let step = 1; step <= maxSteps; step++) {
    if (!newtonRunning && !descentRunning) {
      break;
    }
    t.set('step', step);
    if (newtonRunning) {
      plane.probe(newton);
      [gx, gy] = gradient(s, x, y);
      let [hxx, hxy, hyy] = hessian(s, x, y);
      show(table, 0, gx, gy);
      show(table, 1, hxx, hxy);
      show(table, 2, hxy, hyy);
      t.set('Hessian', shape(hxx, hxy, hyy));
      // Damping: shift H by a multiple of the identity until it is a bowl.
      let shift = 0.0;
      if (damped) {
        while (!(hxx + shift > 0 && (hxx + shift) * (hyy + shift) - hxy * hxy > 0)) {
          shift = shift === 0.0 ? 1.0 : 2.0 * shift;
        }
        t.set('shift', shift);
      }
      const a = hxx + shift;
      const d = hyy + shift;
      const det = a * d - hxy * hxy;
      if (det === 0.0) {
        t.note('The Hessian is singular: H·d = −g has no single solution');
        newtonRunning = false;
      } else {
        // Solve H·d = −g by Cramer's rule.
        const dx = -(d * gx - hxy * gy) / det;
        const dy = -(a * gy - hxy * gx) / det;
        show(table, 3, dx, dy);
        let alpha = 1.0;
        if (damped) { // halve the step until f goes down
          const here = value(s, x, y);
          let halvings = 0;
          while (value(s, x + alpha * dx, y + alpha * dy) > here && halvings < MAX_HALVINGS) {
            alpha = alpha / 2.0;
            halvings += 1;
          }
          t.set('step length', alpha);
        }
        const nx = clamp(x + alpha * dx, plane.xMin(), plane.xMax());
        const ny = clamp(y + alpha * dy, plane.yMin(), plane.yMax());
        plane.path('Newton step', [[x, y], [nx, ny]], false, 'frontier');
        [x, y] = [nx, ny];
        plane.move(newton, x, y);
        plane.extend('Newton trail', x, y);
        [gx, gy] = gradient(s, x, y);
        chart.add('Newton', step, slopeDigits(gx, gy));
        if (gx * gx + gy * gy < limit) {
          newtonRunning = false;
          plane.path('Newton step', []);
          [hxx, hxy, hyy] = hessian(s, x, y);
          t.set('Hessian', shape(hxx, hxy, hyy));
          plane.mark(newton, hxx * hyy - hxy * hxy > 0 && hxx > 0 ? 'done' : 'rejected');
          t.set('Newton stopped after', step);
        }
      }
    }
    if (descentRunning) {
      [gx, gy] = gradient(s, gdX, gdY);
      gdX = clamp(gdX - rate * gx, plane.xMin(), plane.xMax());
      gdY = clamp(gdY - rate * gy, plane.yMin(), plane.yMax());
      plane.move(descent, gdX, gdY);
      plane.extend('descent trail', gdX, gdY);
      [gx, gy] = gradient(s, gdX, gdY);
      chart.add('gradient descent', step, slopeDigits(gx, gy));
      if (gx * gx + gy * gy < limit) {
        descentRunning = false;
        plane.mark(descent, 'done');
        t.set('gradient descent stopped after', step);
      }
    }
  }

  if (newtonRunning || descentRunning) {
    t.note(`Reached the steps limit, ${maxSteps}`);
  }
  return [x, y];
}

interface Input {
  surface: Surface;
  plane: PlaneSpec;
  start: number[];
  damped: boolean;
  rate: number;
  tolerance: number;
  max_steps: number;
}

export function run(input: Input, t: Tracer): void {
  const s = input.surface;
  const plane = t.plane('landscape', input.plane);
  plane.setField(41, 41, (x, y) => fmath.log(1.0 + value(s, x, y)));
  t.legend('path', 'Newton\'s method');
  t.legend('visited', 'Gradient descent');
  t.legend('frontier', 'Newton step');
  t.legend('done', 'Minimum');
  t.legend('rejected', 'Not a minimum');
  t.note('The colours show log(1 + f), so that the floor of a deep valley stands out');
  const table = t.table('Newton', ['gradient g', 'Hessian row 1', 'Hessian row 2', 'step d'], ['x', 'y']);
  const chart = t.plot('slope', ['gradient descent', 'Newton'], 'step', 'log₁₀ of the slope');
  race(plane, table, chart, t, s, input.start, input.damped, input.rate, input.tolerance,
    input.max_steps);
}
