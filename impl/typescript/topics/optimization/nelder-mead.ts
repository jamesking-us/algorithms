// Nelder-Mead: move a triangle downhill by reflecting, expanding, contracting and shrinking it, using values alone.
import type { PlaneSpec, TracedPlane, TracedPlot, Tracer } from '#algoviz';

// A surface is [cx, cy, a, b, c, bend]. With dx and dy measured from (cx, cy),
// f = a·dx² + b·dy² + c·dx·dy + bend·(y − x²)². The first three terms make a tilted bowl;
// the last bends its floor into a curved valley along y = x².
type Surface = number[];

const REFLECT = 1.0; // the reflected point is as far beyond the centroid as the worst corner is before it
const EXPAND = 2.0; // an expansion goes twice as far
const CONTRACT = 0.5; // a contraction goes half as far
const SHRINK = 0.5; // a shrink halves every corner's distance to the best one

/** The function to minimise. Lower is better. */
function value(surface: Surface, x: number, y: number): number {
  const [cx, cy, a, b, c, bend] = surface;
  const dx = x - cx;
  const dy = y - cy;
  const ridge = y - x * x;
  return a * dx * dx + b * dy * dy + c * dx * dy + bend * ridge * ridge;
}

/** The corners from best (lowest value) to worst. Of equal values the earlier corner ranks higher. */
function ranking(values: number[]): number[] {
  const order = [0, 1, 2];
  for (let i = 1; i < 3; i++) {
    let k = i;
    while (k > 0 && values[order[k]] < values[order[k - 1]]) {
      [order[k], order[k - 1]] = [order[k - 1], order[k]];
      k -= 1;
    }
  }
  return order;
}

/** Improve the triangle until its corners' values differ by less than the tolerance. Return the best corner. */
export function nelderMead(
  plane: TracedPlane, chart: TracedPlot, t: Tracer, surface: Surface, start: number[][],
  tolerance: number, maxIterations: number,
): [number, number] {
  const xs = [start[0][0], start[1][0], start[2][0]];
  const ys = [start[0][1], start[1][1], start[2][1]];
  const values = [0.0, 0.0, 0.0];
  const corners: number[] = [];
  for (let k = 0; k < 3; k++) {
    corners.push(plane.add(xs[k], ys[k], 'ABC'[k]));
    plane.probe(corners[k]);
    values[k] = value(surface, xs[k], ys[k]);
  }
  plane.path('simplex', xs.map((x, k) => [x, ys[k]]), true);
  const roles = ['idle', 'idle', 'idle'];
  let evaluations = 3;

  for (let iteration = 0; iteration <= maxIterations; iteration++) {
    const [best, middle, worst] = ranking(values);
    // Colour the best and the worst corner, changing only the marks that are out of date.
    const wanted: [number, string][] = [[best, 'done'], [middle, 'idle'], [worst, 'active']];
    for (const [corner, role] of wanted) {
      if (roles[corner] !== role) {
        roles[corner] = role;
        plane.mark(corners[corner], role);
      }
    }
    chart.add('best value', iteration, values[best]);
    if (values[worst] - values[best] < tolerance) {
      t.note('The corners\' values agree to within the tolerance: the triangle has closed in on a minimum');
      break;
    }
    if (iteration === maxIterations) {
      t.note(`Reached the iterations limit, ${maxIterations}`);
      break;
    }
    t.set('iteration', iteration + 1);

    // Everything happens on the line from the worst corner through the centroid of the other two.
    const ox = (xs[best] + xs[middle]) / 2.0;
    const oy = (ys[best] + ys[middle]) / 2.0;
    const rx = ox + REFLECT * (ox - xs[worst]);
    const ry = oy + REFLECT * (oy - ys[worst]);
    const reflected = plane.add(rx, ry, 'reflect', 'diamond');
    plane.probe(reflected);
    const reflectedValue = value(surface, rx, ry);
    evaluations += 1;
    const trials = [reflected];
    let newX = rx;
    let newY = ry;
    let newValue = reflectedValue;
    let move = 'reflect';

    if (reflectedValue < values[best]) {
      // Better than every corner: this direction is good, so try going twice as far.
      const ex = ox + EXPAND * (rx - ox);
      const ey = oy + EXPAND * (ry - oy);
      const expanded = plane.add(ex, ey, 'expand', 'diamond');
      plane.probe(expanded);
      const expandedValue = value(surface, ex, ey);
      evaluations += 1;
      trials.push(expanded);
      if (expandedValue < reflectedValue) {
        plane.mark(reflected, 'rejected');
        [newX, newY, newValue] = [ex, ey, expandedValue];
        move = 'expand';
      } else {
        plane.mark(expanded, 'rejected');
      }
    } else if (reflectedValue >= values[middle]) {
      // No better than the middle corner: the step was too long. Try a point between.
      let cx: number;
      let cy: number;
      let toBeat: number;
      if (reflectedValue < values[worst]) {
        cx = ox + CONTRACT * (rx - ox); // outside: halfway out towards the reflected point
        cy = oy + CONTRACT * (ry - oy);
        toBeat = reflectedValue;
      } else {
        cx = ox + CONTRACT * (xs[worst] - ox); // inside: halfway back towards the worst corner
        cy = oy + CONTRACT * (ys[worst] - oy);
        toBeat = values[worst];
      }
      const contracted = plane.add(cx, cy, 'contract', 'diamond');
      plane.probe(contracted);
      const contractedValue = value(surface, cx, cy);
      evaluations += 1;
      trials.push(contracted);
      plane.mark(reflected, 'rejected');
      if (contractedValue < toBeat) {
        [newX, newY, newValue] = [cx, cy, contractedValue];
        move = 'contract';
      } else {
        plane.mark(contracted, 'rejected');
        move = 'shrink';
      }
    }

    t.set('move', move);
    if (move === 'shrink') {
      // Nothing on the line helps: pull both other corners halfway towards the best one.
      plane.removeAll(trials);
      for (const k of [middle, worst]) {
        xs[k] = xs[best] + SHRINK * (xs[k] - xs[best]);
        ys[k] = ys[best] + SHRINK * (ys[k] - ys[best]);
        plane.move(corners[k], xs[k], ys[k]);
        plane.probe(corners[k]);
        values[k] = value(surface, xs[k], ys[k]);
        evaluations += 1;
      }
    } else {
      // The worst corner jumps to the accepted point.
      [xs[worst], ys[worst], values[worst]] = [newX, newY, newValue];
      plane.move(corners[worst], newX, newY);
      plane.removeAll(trials);
    }
    plane.path('simplex', xs.map((x, k) => [x, ys[k]]), true);
    t.set('evaluations', evaluations);
  }

  const best = ranking(values)[0];
  plane.mark(corners[best], 'path');
  return [xs[best], ys[best]];
}

interface Input {
  surface: Surface;
  plane: PlaneSpec;
  start: number[][];
  tolerance: number;
  max_iterations: number;
}

export function run(input: Input, t: Tracer): void {
  const surface = input.surface;
  const plane = t.plane('landscape', input.plane);
  plane.setField(41, 41, (x, y) => value(surface, x, y));
  t.legend('done', 'Best corner');
  t.legend('active', 'Worst corner');
  t.note('Lower is better. The method sees only values at points, never a slope');
  const chart = t.plot('progress', ['best value'], 'iteration', 'value');
  nelderMead(plane, chart, t, surface, input.start, input.tolerance, input.max_iterations);
}
