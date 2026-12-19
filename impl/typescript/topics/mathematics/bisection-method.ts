// Bisection method: trap a root between two points where the function has opposite signs, then halve the gap.
import { fmath, type PlaneSpec, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

/** The polynomial at x, by Horner's rule. coefficients[k] multiplies x to the power k. */
function value(coefficients: number[], x: number): number {
  let total = 0.0;
  for (let k = coefficients.length - 1; k >= 0; k--) {
    total = total * x + coefficients[k];
  }
  return total;
}

/** Whether two nonzero numbers are both negative or both positive. Comparing signs, unlike p * q > 0, cannot underflow. */
function sameSign(p: number, q: number): boolean {
  return (p < 0.0) === (q < 0.0);
}

/** Return an x within tolerance of a root in [a, b], or null if f(a) and f(b) have the same sign. */
function bisect(
  coefficients: number[], a: number, b: number, tolerance: number, maxSteps: number,
  plane: TracedPlane, chart: TracedPlot, t: Tracer,
): number | null {
  let fa = value(coefficients, a);
  let fb = value(coefficients, b);
  const left = plane.add(a, fa, 'a');
  const right = plane.add(b, fb, 'b');
  plane.path('bracket', [[a, 0.0], [b, 0.0]], false, 'frontier');
  if (fa === 0.0) {
    plane.mark(left, 'path');
    return a;
  }
  if (fb === 0.0) {
    plane.mark(right, 'path');
    return b;
  }
  if (sameSign(fa, fb)) {
    plane.markAll([left, right], 'rejected');
    t.note('f(a) and f(b) have the same sign, so nothing says a root lies between them: bisection cannot start');
    return null;
  }

  let middle = -1;
  for (let step = 1; step <= maxSteps; step++) {
    const m = a + (b - a) / 2;
    const fm = value(coefficients, m);
    if (middle < 0) {
      middle = plane.add(m, fm, 'm', 'diamond');
    } else {
      plane.move(middle, m, fm);
    }
    plane.probe(middle);
    const error = (b - a) / 2; // the root lies in [a, b], so it is at most this far from m
    chart.add('error bound', step, fmath.log(error) / fmath.log(10.0));
    t.set('m', m);
    t.set('f(m)', fm);
    t.set('error bound', error);
    if (fm === 0.0 || error <= tolerance) {
      plane.mark(middle, 'path');
      return m;
    }
    // The sign test: the root is in whichever half still has a change of sign.
    if (sameSign(fa, fm)) {
      plane.path('dropped half', [[a, 0.0], [m, 0.0]], false, 'rejected');
      a = m;
      fa = fm;
      plane.move(left, a, fa);
    } else {
      plane.path('dropped half', [[m, 0.0], [b, 0.0]], false, 'rejected');
      b = m;
      fb = fm;
      plane.move(right, b, fb);
    }
    plane.path('bracket', [[a, 0.0], [b, 0.0]], false, 'frontier');
  }
  t.note(`Out of steps after ${maxSteps} halvings: the root is somewhere in the bracket`);
  return a + (b - a) / 2;
}

interface Input {
  coefficients: number[];
  plane: PlaneSpec;
  a: number;
  b: number;
  tolerance: number;
  max_steps: number;
}

export function run(input: Input, t: Tracer): void {
  const coefficients = input.coefficients.map((c) => c);
  t.legend('frontier', 'Bracket');
  const plane = t.plane('curve', input.plane);
  const samples = 48;
  const curve: [number, number][] = [];
  for (let k = 0; k <= samples; k++) {
    const x = plane.xMin() + (plane.xMax() - plane.xMin()) * k / samples;
    curve.push([x, value(coefficients, x)]);
  }
  plane.path('curve', curve);
  plane.path('axis', [[plane.xMin(), 0.0], [plane.xMax(), 0.0]]);
  const chart = t.plot('error', ['error bound'], 'step', 'log10 error bound');
  bisect(coefficients, input.a, input.b, input.tolerance, input.max_steps, plane, chart, t);
}
