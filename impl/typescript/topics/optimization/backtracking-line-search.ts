// Backtracking line search: halve a trial step until it lowers the function by enough (the Armijo condition), then take it.
import type { PlaneSpec, TracedPlane, TracedPlot, Tracer } from '#algoviz';

// A surface is [cx, cy, a, b, c, bend]. With dx and dy measured from (cx, cy),
// f = a·dx² + b·dy² + c·dx·dy + bend·(y − x²)²: a tilted bowl whose floor the last term bends.
type Surface = number[];

const SAMPLES = 32; // points on the drawn slice
const MAX_HALVINGS = 30;

/** The function to minimise. Lower is better. */
function value(surface: Surface, x: number, y: number): number {
  const [cx, cy, a, b, c, bend] = surface;
  const dx = x - cx;
  const dy = y - cy;
  const ridge = y - x * x;
  return a * dx * dx + b * dy * dy + c * dx * dy + bend * ridge * ridge;
}

/** The slope along x and along y. */
function gradient(surface: Surface, x: number, y: number): [number, number] {
  const [cx, cy, a, b, c, bend] = surface;
  const dx = x - cx;
  const dy = y - cy;
  const ridge = y - x * x;
  return [2.0 * a * dx + c * dy - 4.0 * bend * x * ridge, 2.0 * b * dy + c * dx + 2.0 * bend * ridge];
}

function clamp(v: number, low: number, high: number): number {
  return Math.min(Math.max(v, low), high);
}

/**
 * Gradient descent whose every step length is found by backtracking. Return where it stops.
 *
 * The slice shows the function along the downhill direction, rescaled so that the first trial step is 1
 * wide and the drop the slope predicts for it is 1 deep: the tangent line always runs from (0, 0) to
 * (1, −1), and the Armijo line from (0, 0) to (1, −sufficient).
 */
export function descend(
  landscape: TracedPlane, slicePlane: TracedPlane, chart: TracedPlot, t: Tracer, surface: Surface,
  start: [number, number], firstStep: number, sufficient: number, tolerance: number, maxSteps: number,
): [number, number] {
  let [x, y] = start;
  const walker = landscape.add(x, y, 'x');
  landscape.path('trail', [[x, y]], false, 'path');
  let here = value(surface, x, y);
  chart.add('value', 0, here);
  const limit = tolerance * tolerance; // compare squared slopes, so no square root is needed
  let trials: number[] = [];
  let evaluations = 0;

  for (let step = 1; step <= maxSteps; step++) {
    landscape.probe(walker);
    const [gx, gy] = gradient(surface, x, y);
    const slope2 = gx * gx + gy * gy; // the slope along the downhill direction is −slope2
    if (slope2 < limit) {
      t.note('The slope is below the tolerance: stop');
      return [x, y];
    }
    t.set('step', step);
    slicePlane.removeAll(trials);
    trials = [];
    const scale = firstStep * slope2; // the drop the tangent predicts for the first trial step
    const curve: [number, number][] = [];
    for (let k = 0; k <= SAMPLES; k++) {
      const share = k / SAMPLES;
      const along = value(surface, x - firstStep * share * gx, y - firstStep * share * gy);
      curve.push([share, clamp((along - here) / scale, slicePlane.yMin(), slicePlane.yMax())]);
    }
    slicePlane.path('f along the step', curve);

    let alpha = firstStep;
    let halvings = 0;
    const trial = landscape.add(x, y, 'trial', 'diamond');
    let tx: number;
    let ty: number;
    let there: number;
    while (true) {
      tx = x - alpha * gx;
      ty = y - alpha * gy;
      landscape.move(trial, clamp(tx, landscape.xMin(), landscape.xMax()),
        clamp(ty, landscape.yMin(), landscape.yMax()));
      there = value(surface, tx, ty);
      evaluations += 1;
      const point = slicePlane.add(alpha / firstStep,
        clamp((there - here) / scale, slicePlane.yMin(), slicePlane.yMax()),
        null, 'diamond');
      slicePlane.probe(point);
      trials.push(point);
      // Armijo: the step must achieve at least a fixed share of the drop the slope promises.
      if (there <= here - sufficient * alpha * slope2) {
        slicePlane.mark(point, 'done');
        break;
      }
      slicePlane.mark(point, 'rejected');
      if (halvings === MAX_HALVINGS) {
        t.note('The step has shrunk to nothing without enough decrease: stop');
        landscape.remove(trial);
        return [x, y];
      }
      alpha = alpha / 2.0;
      halvings += 1;
    }
    t.set('halvings', halvings);
    t.set('step size', alpha);
    t.set('evaluations', evaluations);
    landscape.remove(trial);
    [x, y, here] = [tx, ty, there];
    landscape.move(walker, x, y);
    landscape.extend('trail', x, y);
    chart.add('value', step, here);
  }

  t.note(`Reached the steps limit, ${maxSteps}`);
  return [x, y];
}

interface Input {
  surface: Surface;
  plane: PlaneSpec;
  slice: PlaneSpec;
  sufficient: number;
  start: [number, number];
  first_step: number;
  tolerance: number;
  max_steps: number;
}

export function run(input: Input, t: Tracer): void {
  const surface = input.surface;
  const landscape = t.plane('landscape', input.plane);
  landscape.setField(41, 41, (x, y) => value(surface, x, y));
  const slicePlane = t.plane('slice', input.slice);
  const sufficient = input.sufficient;
  slicePlane.path('tangent', [[0.0, 0.0], [1.0, -1.0]]);
  slicePlane.path('Armijo line', [[0.0, 0.0], [1.0, -sufficient]], false, 'frontier');
  t.legend('frontier', 'Armijo line');
  t.legend('done', 'Accepted step');
  t.note('Lower is better. Each step goes downhill; the slice below shows the function along that direction');
  const chart = t.plot('value', ['value'], 'step', 'value');
  descend(landscape, slicePlane, chart, t, surface, [input.start[0], input.start[1]], input.first_step,
    sufficient, input.tolerance, input.max_steps);
}
