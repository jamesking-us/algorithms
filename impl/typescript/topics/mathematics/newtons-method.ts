// Newton's method: find where a curve crosses zero by following its tangent line, again and again.
import type { PlaneSpec, TracedPlane, TracedPlot, Tracer } from '#algoviz';

/** The polynomial at x, by Horner's rule. coefficients[k] multiplies x to the power k. */
function value(coefficients: number[], x: number): number {
  let total = 0.0;
  for (let k = coefficients.length - 1; k >= 0; k--) {
    total = total * x + coefficients[k];
  }
  return total;
}

/** The derivative of the polynomial at x: the slope of its tangent line there. */
function slope(coefficients: number[], x: number): number {
  let total = 0.0;
  for (let k = coefficients.length - 1; k > 0; k--) {
    total = total * x + k * coefficients[k];
  }
  return total;
}

/** Return an x where the polynomial is within tolerance of zero, or null if the method does not get there. */
function newton(
  coefficients: number[], x: number, tolerance: number, maxSteps: number,
  plane: TracedPlane, chart: TracedPlot, t: Tracer,
): number | null {
  for (let step = 0; step <= maxSteps; step++) {
    const y = value(coefficients, x);
    const point = plane.add(x, y, `x${step}`);
    chart.add('estimate', step, x);
    t.set('x', x);
    t.set('f(x)', y);
    if (Math.abs(y) <= tolerance) {
      plane.mark(point, 'path');
      return x;
    }
    if (step === maxSteps) {
      break;
    }
    const m = slope(coefficients, x);
    if (m === 0.0) {
      t.note('The tangent here is flat. It never meets the axis, so there is no next estimate.');
      plane.mark(point, 'rejected');
      return null;
    }
    const nextX = x - y / m; // where the tangent line at (x, y) crosses the axis
    plane.path('tangent', [[x, y], [nextX, 0.0]], false, 'active');
    x = nextX;
  }
  t.note(`Still not at a root after ${maxSteps} steps: give up`);
  return null;
}

interface Input {
  coefficients: number[];
  plane: PlaneSpec;
  start: number;
  tolerance: number;
  max_steps: number;
}

export function run(input: Input, t: Tracer): void {
  const coefficients = [...input.coefficients];
  const plane = t.plane('curve', input.plane);
  const samples = 48;
  const curve: [number, number][] = [];
  for (let k = 0; k <= samples; k++) {
    const x = plane.xMin() + (plane.xMax() - plane.xMin()) * k / samples;
    curve.push([x, value(coefficients, x)]);
  }
  plane.path('curve', curve);
  plane.path('axis', [[plane.xMin(), 0.0], [plane.xMax(), 0.0]]);
  const chart = t.plot('estimates', ['estimate'], 'step', 'x');
  newton(coefficients, input.start, input.tolerance, input.max_steps, plane, chart, t);
}
