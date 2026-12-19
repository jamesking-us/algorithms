// Worley noise (cellular noise): the distance from each point to the nearest of a few random feature points.
//
// Scatter feature points at random. The noise at a point p is built from F1(p), the distance to the nearest feature
// point, and F2(p), the distance to the second nearest. F1 is 0 at every feature point and rises away from it, like
// cells seen under a microscope; F2 - F1 is 0 exactly where two features are equally near, so it draws the borders
// between the cells (the Voronoi diagram) and is large in their middles. Distances are Euclidean, computed with the
// exact-everywhere `fmath`, or Manhattan (|dx| + |dy|), which makes the cells diamond-cornered.
import { Prng, fmath, type TracedGrid, type TracedPlane, type Tracer } from '#algoviz';

/** How far apart two points are that differ by (dx, dy). */
function distance(metric: string, dx: number, dy: number): number {
  if (metric === 'manhattan') {
    return Math.abs(dx) + Math.abs(dy);
  }
  const squared = dx * dx + dy * dy;
  if (squared === 0.0) {
    return 0.0;
  }
  return fmath.exp(0.5 * fmath.log(squared)); // the square root, the same in every language
}

/** The nearest and second-nearest features to (x, y) and their distances F1 and F2. Ties go to the feature
 * listed first. With a single feature there is no second: it is -1 and F2 is F1. */
function twoNearest(features: [number, number][], metric: string, x: number, y: number): [number, number, number, number] {
  let first = -1;
  let second = -1;
  let f1 = 0.0;
  let f2 = 0.0;
  for (let k = 0; k < features.length; k++) {
    const [fx, fy] = features[k];
    const d = distance(metric, x - fx, y - fy);
    if (first < 0 || d < f1) {
      [second, f2] = [first, f1];
      [first, f1] = [k, d];
    } else if (second < 0 || d < f2) {
      [second, f2] = [k, d];
    }
  }
  if (second < 0) {
    f2 = f1;
  }
  return [first, second, f1, f2];
}

/** F1 or F2 - F1 at (x, y). */
function noise(features: [number, number][], metric: string, pattern: string, x: number, y: number): number {
  const [, , f1, f2] = twoNearest(features, metric, x, y);
  return pattern === 'F1' ? f1 : f2 - f1;
}

/** Fill the table with the noise at the centre of every unit square, moving a probe over the plane and joining
 * it to the features it measures from, then colour the whole plane with the noise. */
function worley(
  plane: TracedPlane,
  table: TracedGrid,
  features: [number, number][],
  metric: string,
  pattern: string,
  size: number,
): void {
  const probe = plane.add(0.5, 0.5, 'sample', 'diamond');
  for (let r = 0; r < size; r++) {
    const y = size - r - 0.5; // the table's top row is the top of the plane
    for (let c = 0; c < size; c++) {
      const x = c + 0.5;
      plane.move(probe, x, y);
      const [first, second, f1, f2] = twoNearest(features, metric, x, y);
      plane.pair(probe, first);
      if (pattern === 'F1') {
        table.setReal(r, c, f1);
      } else {
        if (second >= 0) {
          plane.pair(probe, second);
        }
        table.setReal(r, c, f2 - f1);
      }
    }
  }
  plane.remove(probe);
  plane.setField(4 * size + 1, 4 * size + 1, (x, y) => noise(features, metric, pattern, x, y));
}

interface Input {
  size: number;
  features: number;
  metric: string;
  pattern: string;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  const size = input.size;
  const prng = new Prng(input.seed);
  const plane = t.plane('noise', { x_min: 0, x_max: size, y_min: 0, y_max: size });
  const features: [number, number][] = [];
  for (let k = 0; k < input.features; k++) {
    const x = size * prng.nextDouble();
    const y = size * prng.nextDouble();
    features.push([x, y]);
    plane.add(x, y, `f${k}`);
  }
  const table = t.table(
    'samples',
    Array.from({ length: size }, (_, r) => `${size - 1 - r}.5`),
    Array.from({ length: size }, (_, c) => `${c}.5`),
  );
  t.set('pattern', input.pattern);
  t.set('metric', input.metric);
  worley(plane, table, features, input.metric, input.pattern, size);
}
