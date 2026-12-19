// Coordinate descent: minimise along one axis at a time, raced against gradient descent from the same start.
import type { PlaneSpec, TracedPlane, TracedPlot, Tracer } from '#algoviz';

// A bowl is [cx, cy, a, b, c]: f = a·dx² + b·dy² + c·dx·dy with dx and dy measured from its
// lowest point (cx, cy). The cross term c tilts the bowl away from the axes; 4ab > c² keeps it a bowl.
type Bowl = number[];

/** The function to minimise. Lower is better. */
function value(bowl: Bowl, x: number, y: number): number {
  const [cx, cy, a, b, c] = bowl;
  const dx = x - cx;
  const dy = y - cy;
  return a * dx * dx + b * dy * dy + c * dx * dy;
}

/** The slope along x and along y. */
function gradient(bowl: Bowl, x: number, y: number): [number, number] {
  const [cx, cy, a, b, c] = bowl;
  const dx = x - cx;
  const dy = y - cy;
  return [2.0 * a * dx + c * dy, 2.0 * b * dy + c * dx];
}

/** The lowest point of the bowl along the horizontal line through y: where the slope along x is zero. */
function bestX(bowl: Bowl, y: number): number {
  const [cx, cy, a, , c] = bowl;
  return cx - c * (y - cy) / (2.0 * a);
}

/** The lowest point along the vertical line through x. */
function bestY(bowl: Bowl, x: number): number {
  const [cx, cy, , b, c] = bowl;
  return cy - c * (x - cx) / (2.0 * b);
}

/** One step of each method in turn until both have settled or the steps run out. Return where each ends. */
export function race(
  plane: TracedPlane, chart: TracedPlot, t: Tracer, bowl: Bowl, start: [number, number], rate: number,
  tolerance: number, maxSteps: number,
): [[number, number], [number, number]] {
  let [cdX, cdY] = start;
  let [gdX, gdY] = start;
  const coordinate = plane.add(cdX, cdY, 'coordinate');
  plane.path('coordinate trail', [[cdX, cdY]], false, 'tree');
  const gradientWalker = plane.add(gdX, gdY, 'gradient');
  plane.path('gradient trail', [[gdX, gdY]], false, 'active');
  chart.add('coordinate', 0, value(bowl, cdX, cdY));
  chart.add('gradient', 0, value(bowl, gdX, gdY));
  let cdRunning = true;
  let gdRunning = true;
  const limit = tolerance * tolerance; // compare squared slopes, so no square root is needed

  for (let step = 1; step <= maxSteps; step++) {
    if (!cdRunning && !gdRunning) {
      break;
    }
    t.set('step', step);
    if (cdRunning) {
      const [gx, gy] = gradient(bowl, cdX, cdY);
      if (gx * gx + gy * gy < limit) {
        cdRunning = false;
        plane.mark(coordinate, 'done');
        plane.path('line', []);
        t.set('coordinate settled after', step - 1);
      } else {
        // Odd steps search along x, even steps along y; each jumps straight to the lowest point of its line.
        if (step % 2 === 1) {
          plane.path('line', [[plane.xMin(), cdY], [plane.xMax(), cdY]], false, 'frontier');
          cdX = bestX(bowl, cdY);
        } else {
          plane.path('line', [[cdX, plane.yMin()], [cdX, plane.yMax()]], false, 'frontier');
          cdY = bestY(bowl, cdX);
        }
        plane.move(coordinate, cdX, cdY);
        plane.extend('coordinate trail', cdX, cdY);
        chart.add('coordinate', step, value(bowl, cdX, cdY));
      }
    }
    if (gdRunning) {
      const [gx, gy] = gradient(bowl, gdX, gdY);
      if (gx * gx + gy * gy < limit) {
        gdRunning = false;
        plane.mark(gradientWalker, 'done');
        t.set('gradient settled after', step - 1);
      } else {
        // Both coordinates at once, a fixed share of the slope; the edge of the map stops a step.
        gdX = Math.min(Math.max(gdX - rate * gx, plane.xMin()), plane.xMax());
        gdY = Math.min(Math.max(gdY - rate * gy, plane.yMin()), plane.yMax());
        plane.move(gradientWalker, gdX, gdY);
        plane.extend('gradient trail', gdX, gdY);
        chart.add('gradient', step, value(bowl, gdX, gdY));
      }
    }
  }

  if (cdRunning || gdRunning) {
    t.note(`Reached the steps limit, ${maxSteps}`);
  }
  return [[cdX, cdY], [gdX, gdY]];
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
  plane.setField(41, 41, (x, y) => value(bowl, x, y));
  t.legend('frontier', 'Line being searched');
  t.legend('tree', 'Coordinate descent');
  t.legend('active', 'Gradient descent');
  t.note('Lower is better. Coordinate descent changes one coordinate per step; gradient descent changes both');
  const chart = t.plot('value', ['coordinate', 'gradient'], 'step', 'value');
  race(plane, chart, t, bowl, [input.start[0], input.start[1]], input.rate, input.tolerance,
    input.max_steps);
}
