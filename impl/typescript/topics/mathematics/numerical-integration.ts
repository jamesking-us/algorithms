// Trapezoid and Simpson's rules: estimate the area under a curve from its values at equally spaced points.
//
// The trapezoid rule joins neighbouring points with straight lines. Simpson's rule puts a parabola through
// each pair of panels. Halving the panels keeps every point already used, so only the new midpoints cost
// an evaluation.
import { fmath, type PlaneSpec, type TracedGrid, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

/** sin x, or a polynomial whose coefficients[k] multiplies x to the power k. */
class Function {
  kind: string;
  coefficients: number[];

  constructor(kind: string, coefficients: number[]) {
    this.kind = kind;
    this.coefficients = coefficients;
  }

  at(x: number): number {
    if (this.kind === 'sine') {
      return fmath.sin(x);
    }
    let total = 0.0;
    for (let k = this.coefficients.length - 1; k >= 0; k--) {
      total = total * x + this.coefficients[k];
    }
    return total;
  }

  /** The area from a to b worked out on paper: from the antiderivative, -cos x or the polynomial's. */
  exactIntegral(a: number, b: number): number {
    if (this.kind === 'sine') {
      return fmath.cos(a) - fmath.cos(b);
    }
    return this.antiderivative(b) - this.antiderivative(a);
  }

  antiderivative(x: number): number {
    let total = 0.0;
    for (let k = this.coefficients.length - 1; k >= 0; k--) {
      total = total * x + this.coefficients[k] / (k + 1);
    }
    return total * x;
  }
}

/** h times (half the first value, every value in between, half the last). */
function trapezoid(ys: number[], h: number): number {
  let total = (ys[0] + ys[ys.length - 1]) / 2;
  for (let i = 1; i < ys.length - 1; i++) {
    total += ys[i];
  }
  return total * h;
}

/** h/3 times the values weighted 1, 4, 2, 4, ..., 2, 4, 1. Needs an even number of panels. */
function simpson(ys: number[], h: number): number {
  let total = ys[0] + ys[ys.length - 1];
  for (let i = 1; i < ys.length - 1; i++) {
    total += (i % 2 === 1 ? 4.0 : 2.0) * ys[i];
  }
  return total * h / 3;
}

/** log10 of the error, so that each step down the chart is one more correct digit. Zero counts as 1e-16. */
function logError(estimate: number, exact: number): number {
  return fmath.log(Math.max(Math.abs(estimate - exact), 1e-16)) / fmath.log(10.0);
}

/** The panels as one closed line: up each side, along each straight top, and back along the axis. */
function trapezoidOutline(xs: number[], ys: number[]): [number, number][] {
  const outline: [number, number][] = [[xs[0], 0.0], [xs[0], ys[0]]];
  for (let i = 1; i < xs.length; i++) {
    outline.push([xs[i], ys[i]]);
    outline.push([xs[i], 0.0]);
    if (i < xs.length - 1) {
      outline.push([xs[i], ys[i]]);
    }
  }
  return outline;
}

/** Each pair of panels topped by the parabola through its three points, drawn as eight short pieces. */
function simpsonOutline(xs: number[], ys: number[], h: number): [number, number][] {
  const outline: [number, number][] = [[xs[0], 0.0], [xs[0], ys[0]]];
  for (let i = 0; i < xs.length - 2; i += 2) {
    const y0 = ys[i];
    const y1 = ys[i + 1];
    const y2 = ys[i + 2];
    for (let k = 1; k < 9; k++) {
      const s = k / 4; // how far along the pair, in panels: 0 at its left end, 2 at its right
      const y = y0 * (s - 1) * (s - 2) / 2 - y1 * s * (s - 2) + y2 * s * (s - 1) / 2;
      outline.push([xs[i] + s * h, y]);
    }
    outline.push([xs[i + 2], 0.0]);
    if (i + 2 < xs.length - 1) {
      outline.push([xs[i + 2], ys[i + 2]]);
    }
  }
  return outline;
}

/** Return the trapezoid and Simpson estimates with maxPanels panels, after showing every halving on the way. */
function integrate(
  f: Function, a: number, b: number, maxPanels: number,
  plane: TracedPlane, table: TracedGrid, chart: TracedPlot, t: Tracer,
): [number, number] {
  const exact = f.exactIntegral(a, b);
  t.set('exact area', exact);
  let xs = [a, b];
  let ys = [f.at(a), f.at(b)];
  plane.add(a, ys[0]);
  plane.add(b, ys[1]);
  let panels = 1;
  let column = 0;
  let estimates: [number, number] = [0.0, 0.0];
  while (panels < maxPanels) {
    panels *= 2;
    const h = (b - a) / panels;
    // Keep the old points and evaluate f only at the midpoints between them.
    const newXs = [a];
    const newYs = [ys[0]];
    for (let i = 1; i <= panels; i++) {
      if (i % 2 === 0) {
        newXs.push(xs[i / 2]);
        newYs.push(ys[i / 2]);
      } else {
        const x = a + i * h;
        const y = f.at(x);
        const point = plane.add(x, y);
        plane.probe(point);
        newXs.push(x);
        newYs.push(y);
      }
    }
    xs = newXs;
    ys = newYs;
    t.set('panels', panels);
    t.set('evaluations of f', panels + 1);
    const byTrapezoid = trapezoid(ys, h);
    plane.path('parabolas', []);
    plane.path('trapezoids', trapezoidOutline(xs, ys), true, 'frontier');
    table.setReal(0, column, byTrapezoid);
    table.setReal(1, column, Math.abs(byTrapezoid - exact));
    chart.add('trapezoid', panels, logError(byTrapezoid, exact));
    const bySimpson = simpson(ys, h);
    plane.path('parabolas', simpsonOutline(xs, ys, h), true, 'path');
    table.setReal(2, column, bySimpson);
    table.setReal(3, column, Math.abs(bySimpson - exact));
    chart.add('Simpson', panels, logError(bySimpson, exact));
    estimates = [byTrapezoid, bySimpson];
    column++;
  }
  return estimates;
}

interface Input {
  function: string;
  coefficients?: number[];
  a: number;
  b: number;
  max_panels: number;
  plane: PlaneSpec;
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'Trapezoids');
  t.legend('path', "Simpson's parabolas");
  const f = new Function(input.function, [...(input.coefficients ?? [])]);
  const a = input.a;
  const b = input.b;
  const maxPanels = input.max_panels;
  const plane = t.plane('curve', input.plane);
  const samples = 64;
  const curve: [number, number][] = [];
  for (let k = 0; k <= samples; k++) {
    const x = plane.xMin() + (plane.xMax() - plane.xMin()) * k / samples;
    curve.push([x, f.at(x)]);
  }
  plane.path('curve', curve);
  plane.path('axis', [[plane.xMin(), 0.0], [plane.xMax(), 0.0]]);
  const columns: string[] = [];
  let panels = 2;
  while (panels <= maxPanels) {
    columns.push(String(panels));
    panels *= 2;
  }
  const table = t.table('estimates', ['trapezoid', 'trapezoid error', 'Simpson', 'Simpson error'], columns);
  const chart = t.plot('errors', ['trapezoid', 'Simpson'], 'panels', 'log10 error');
  integrate(f, a, b, maxPanels, plane, table, chart, t);
}
