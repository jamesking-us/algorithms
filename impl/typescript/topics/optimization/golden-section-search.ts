// Golden-section search: shrink a bracket around the minimum of a one-dimensional function, one new evaluation per step.
import type { PlaneSpec, TracedPlane, TracedPlot, Tracer } from '#algoviz';

// 1/φ, where φ = (1 + √5) / 2 is the golden ratio. It is the one share of the bracket for
// which the interior point that survives a step sits exactly where the next step needs it.
const INV_PHI = 0.6180339887498949;

/** The polynomial c0 + c1·x + c2·x² + ..., evaluated from the highest power down (Horner's rule). */
function value(coefficients: number[], x: number): number {
  let total = 0.0;
  for (let k = coefficients.length - 1; k >= 0; k--) {
    total = total * x + coefficients[k];
  }
  return total;
}

/** Shrink [a, b] until it is narrower than the tolerance. Return its midpoint. */
export function goldenSectionSearch(
  plane: TracedPlane, chart: TracedPlot, t: Tracer, coefficients: number[], a: number, b: number,
  tolerance: number, maxSteps: number,
): number {
  const baseline = plane.yMin();
  const left = plane.add(a, baseline, 'a', 'diamond');
  const right = plane.add(b, baseline, 'b', 'diamond');
  plane.path('bracket', [[a, baseline], [b, baseline]], false, 'frontier');
  // Two interior points, each the golden share of the bracket in from one end.
  let c = b - INV_PHI * (b - a);
  let d = a + INV_PHI * (b - a);
  let fc = value(coefficients, c);
  let fd = value(coefficients, d);
  const innerC = plane.add(c, fc, 'c');
  plane.probe(innerC);
  const innerD = plane.add(d, fd, 'd');
  plane.probe(innerD);
  let evaluations = 2;
  t.set('evaluations', evaluations);
  chart.add('width', 0, b - a);

  for (let step = 1; step <= maxSteps; step++) {
    if (b - a < tolerance) {
      break;
    }
    t.set('step', step);
    plane.pair(innerC, innerD);
    if (fc < fd) {
      // The minimum cannot lie right of d: d becomes the new right end, c the new d.
      b = d;
      plane.move(right, b, baseline);
      [d, fd] = [c, fc];
      plane.move(innerD, d, fd);
      c = b - INV_PHI * (b - a);
      fc = value(coefficients, c);
      plane.move(innerC, c, fc);
      plane.probe(innerC);
    } else {
      // The minimum cannot lie left of c: c becomes the new left end, d the new c.
      a = c;
      plane.move(left, a, baseline);
      [c, fc] = [d, fd];
      plane.move(innerC, c, fc);
      d = a + INV_PHI * (b - a);
      fd = value(coefficients, d);
      plane.move(innerD, d, fd);
      plane.probe(innerD);
    }
    evaluations += 1;
    t.set('evaluations', evaluations);
    plane.path('bracket', [[a, baseline], [b, baseline]], false, 'frontier');
    chart.add('width', step, b - a);
  }

  if (b - a >= tolerance) {
    t.note(`Reached the steps limit, ${maxSteps}`);
  }
  const middle = (a + b) / 2.0;
  const answer = plane.add(middle, value(coefficients, middle), 'minimum', 'diamond');
  plane.mark(answer, 'path');
  t.set('minimum at', middle);
  return middle;
}

interface Input {
  coefficients: number[];
  plane: PlaneSpec;
  bracket: [number, number];
  tolerance: number;
  max_steps: number;
}

export function run(input: Input, t: Tracer): void {
  const coefficients = input.coefficients;
  const plane = t.plane('function', input.plane);
  const [a, b] = input.bracket;
  // The curve itself, for the reader. The search sees only the values it asks for.
  const samples = 48;
  const curve: [number, number][] = [];
  for (let k = 0; k <= samples; k++) {
    const x = a + (b - a) * k / samples;
    curve.push([x, value(coefficients, x)]);
  }
  plane.path('f(x)', curve);
  const chart = t.plot('bracket', ['width'], 'step', 'width of the bracket');
  goldenSectionSearch(plane, chart, t, coefficients, a, b, input.tolerance, input.max_steps);
}
