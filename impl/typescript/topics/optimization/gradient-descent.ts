// Gradient descent: walk downhill, each step in proportion to the slope, until the ground is flat.
import type { PlaneSpec, TracedPlane, TracedPlot, Tracer } from '#algoviz';

// A bowl is [cx, cy, a, b]: its lowest point and how steeply it rises along x and along y.
type Bowl = number[];

/** The function to minimise: zero at the bowl's centre and rising in every direction. Lower is better. */
function value(bowl: Bowl, x: number, y: number): number {
  const [cx, cy, a, b] = bowl;
  const dx = x - cx;
  const dy = y - cy;
  return a * dx * dx + b * dy * dy;
}

/** The slope at a position: how fast the value rises along x and along y. It points uphill. */
function gradient(bowl: Bowl, x: number, y: number): [number, number] {
  const [cx, cy, a, b] = bowl;
  return [2.0 * a * (x - cx), 2.0 * b * (y - cy)];
}

/** Step downhill from the start until the slope is below the tolerance or the steps run out. */
export function gradientDescent(
  plane: TracedPlane, chart: TracedPlot, t: Tracer, bowl: Bowl, start: [number, number],
  rate: number, tolerance: number, maxSteps: number,
): [number, number] {
  let [x, y] = start;
  const guess = plane.add(x, y, 'guess');
  plane.path('trail', [[x, y]]);
  chart.add('value', 0, value(bowl, x, y));

  for (let step = 1; step <= maxSteps; step++) {
    t.set('step', step);
    plane.probe(guess);
    const [gx, gy] = gradient(bowl, x, y);
    const slope = Math.sqrt(gx * gx + gy * gy);
    t.set('slope', slope);
    if (slope < tolerance) {
      plane.mark(guess, 'done');
      return [x, y];
    }

    // Step against the gradient: downhill, and further where the ground is steeper.
    x = x - rate * gx;
    y = y - rate * gy;
    // A step that would leave the map stops at its edge.
    x = Math.min(Math.max(x, plane.xMin()), plane.xMax());
    y = Math.min(Math.max(y, plane.yMin()), plane.yMax());
    plane.move(guess, x, y);
    plane.extend('trail', x, y);
    chart.add('value', step, value(bowl, x, y));
  }

  t.note('Out of steps, and the ground here is still not flat');
  return [x, y];
}

interface Input {
  bowl: Bowl;
  plane: PlaneSpec;
  start: [number, number];
  rate: number;
  tolerance: number;
  max_steps: number;
}

export function run(input: Input, t: Tracer): void {
  const bowl = input.bowl;
  const plane = t.plane('landscape', input.plane);
  plane.setField(33, 33, (x, y) => value(bowl, x, y), true);
  t.note('On this landscape lower is better: the aim is the bottom of the bowl');
  const chart = t.plot('value', ['value'], 'step', 'value');
  gradientDescent(
    plane, chart, t, bowl, [input.start[0], input.start[1]], input.rate, input.tolerance,
    input.max_steps,
  );
}
