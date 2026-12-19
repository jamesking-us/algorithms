// Secant method: find a root by following the line through the last two estimates to where it crosses zero.
import { fmath, type PlaneSpec, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

/** The polynomial at x, by Horner's rule. coefficients[k] multiplies x to the power k. */
function value(coefficients: number[], x: number): number {
  let total = 0.0;
  for (let k = coefficients.length - 1; k >= 0; k--) {
    total = total * x + coefficients[k];
  }
  return total;
}

/** log10 |y|, the size of f(x) as a power of ten: -6 means f(x) is about 0.000001. Zero counts as 1e-16. */
function digits(y: number): number {
  return fmath.log(Math.max(Math.abs(y), 1e-16)) / fmath.log(10.0);
}

/** Return an x where the polynomial is within tolerance of zero, or null if the method does not get there. */
function secant(
  coefficients: number[], x0: number, x1: number, tolerance: number, maxSteps: number,
  plane: TracedPlane, chart: TracedPlot, t: Tracer,
): number | null {
  let f0 = value(coefficients, x0);
  let f1 = value(coefficients, x1);
  let older = plane.add(x0, f0, 'x0');
  let newer = plane.add(x1, f1, 'x1');
  chart.add('secant', 1, digits(f0));
  chart.add('secant', 2, digits(f1));
  for (let step = 2; step < maxSteps + 2; step++) {
    if (Math.abs(f1) <= tolerance) {
      plane.mark(newer, 'path');
      return x1;
    }
    if (f1 === f0) {
      t.note('The last two points are level: the line through them never meets the axis');
      plane.markAll([older, newer], 'rejected');
      return null;
    }
    const x2 = x1 - f1 * (x1 - x0) / (f1 - f0); // where the line through (x0, f0) and (x1, f1) crosses the axis
    if (Math.abs(x2) > 1e6) {
      t.note('The line through the last two points is nearly level and sends the next estimate far away: give up');
      return null;
    }
    plane.path('secant', [[x0, f0], [x1, f1], [x2, 0.0]], false, 'active');
    const f2 = value(coefficients, x2);
    plane.mark(older, 'visited');
    older = newer;
    newer = plane.add(x2, f2, `x${step}`);
    chart.add('secant', step + 1, digits(f2));
    t.set('x', x2);
    t.set('f(x)', f2);
    x0 = x1;
    f0 = f1;
    x1 = x2;
    f1 = f2;
  }
  if (Math.abs(f1) <= tolerance) {
    plane.mark(newer, 'path');
    return x1;
  }
  t.note(`Still not at a root after ${maxSteps} steps: give up`);
  return null;
}

/** Bisection on the same function, for comparison: only how close each midpoint is to a root is drawn. */
function bisection(coefficients: number[], a: number, b: number, tolerance: number, maxSteps: number, chart: TracedPlot): number | null {
  let fa = value(coefficients, a);
  const fb = value(coefficients, b);
  chart.add('bisection', 1, digits(fa));
  chart.add('bisection', 2, digits(fb));
  for (let step = 1; step <= maxSteps; step++) {
    const m = a + (b - a) / 2;
    const fm = value(coefficients, m);
    chart.add('bisection', step + 2, digits(fm));
    if (Math.abs(fm) <= tolerance) {
      return m;
    }
    if ((fa < 0.0) === (fm < 0.0)) {
      a = m;
      fa = fm;
    } else {
      b = m;
    }
  }
  return null;
}

interface Input {
  coefficients: number[];
  plane: PlaneSpec;
  x0: number;
  x1: number;
  tolerance: number;
  max_steps: number;
  bisection_steps: number;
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
  const chart = t.plot('accuracy', ['secant', 'bisection'], 'evaluations of f', 'log10 |f(x)|');
  const x0 = input.x0;
  const x1 = input.x1;
  secant(coefficients, x0, x1, input.tolerance, input.max_steps, plane, chart, t);
  const f0 = value(coefficients, x0);
  const f1 = value(coefficients, x1);
  if (f0 !== 0.0 && f1 !== 0.0 && (f0 < 0.0) !== (f1 < 0.0)) {
    t.note('For comparison, bisection on the same function, starting from the same two points');
    bisection(coefficients, x0, x1, input.tolerance, input.bisection_steps, chart);
  } else {
    t.note('f has the same sign at both starting points, so bisection could not even start from them');
  }
}
