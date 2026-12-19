// Monte Carlo estimation: estimate pi by throwing random points at a square and counting how many land inside a quarter circle.
import { fmath, Prng, type PlaneSpec, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

/** Points along the arc of radius 1 from (1, 0) to (0, 1), for drawing it. */
function quarterCircle(segments: number): [number, number][] {
  const arc: [number, number][] = [];
  for (let k = 0; k <= segments; k++) {
    const angle = fmath.PI / 2 * k / segments;
    arc.push([fmath.cos(angle), fmath.sin(angle)]);
  }
  return arc;
}

/**
 * Return an estimate of pi from `count` random points in the unit square.
 *
 * The quarter circle covers pi/4 of the square, so that is the share of points expected inside it.
 */
function estimatePi(plane: TracedPlane, chart: TracedPlot, t: Tracer, count: number, prng: Prng): number {
  let inside = 0;
  let estimate = 0.0;
  for (let thrown = 1; thrown <= count; thrown++) {
    const x = prng.nextDouble();
    const y = prng.nextDouble();
    const point = plane.add(x, y);
    if (x * x + y * y <= 1.0) {
      inside += 1;
      plane.group(point, 0);
    } else {
      plane.group(point, 1);
    }
    estimate = 4.0 * inside / thrown;
    chart.add('estimate', thrown, estimate);
  }
  t.set('points', count);
  t.set('inside', inside);
  t.set('estimate', estimate);
  return estimate;
}

interface Input {
  plane: PlaneSpec;
  points: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('square', input.plane);
  plane.path('quarter circle', quarterCircle(32));
  const chart = t.plot('running estimate', ['estimate', 'pi'], 'points', 'estimate');
  chart.add('pi', 0, fmath.PI); // the true value, drawn as a level line to compare against
  chart.add('pi', input.points, fmath.PI);
  estimatePi(plane, chart, t, input.points, new Prng(input.seed));
}
