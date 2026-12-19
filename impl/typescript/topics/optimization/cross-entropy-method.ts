// Cross-entropy method: sample from a Gaussian, keep the best samples, refit the Gaussian to them, repeat.
import { Prng, fmath, type PlaneSpec, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

/** A hill: centre x, centre y, height and width. */
type Hill = [number, number, number, number];

const OUTLINE = 24; // corners of the polygon drawn for the Gaussian's outline

/** The landscape: a sum of smooth hills. Higher is better. */
function height(hills: Hill[], x: number, y: number): number {
  let total = 0.0;
  for (const [cx, cy, tall, wide] of hills) {
    const dx = x - cx;
    const dy = y - cy;
    total += tall * fmath.exp(-(dx * dx + dy * dy) / (2.0 * wide * wide));
  }
  return total;
}

/**
 * The square root by Newton's iteration, written out so that all four languages get the same digits.
 *
 * Starting above the root, each step at least halves the distance to it, and 60 steps are plenty for the
 * spreads and radii met here. In your own code, call the library's sqrt.
 */
function squareRoot(value: number): number {
  if (value <= 0.0) {
    return 0.0;
  }
  let root = (value + 1.0) / 2.0; // never below the true root
  for (let i = 0; i < 60; i++) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

/** Two independent standard normal numbers from two uniform ones (the Box-Muller transform). */
function gaussianPair(prng: Prng): [number, number] {
  const u = 1.0 - prng.nextDouble(); // in (0, 1], so its logarithm is finite
  const v = prng.nextDouble();
  const radius = squareRoot(-2.0 * fmath.log(u));
  const angle = 2.0 * fmath.PI * v;
  return [radius * fmath.cos(angle), radius * fmath.sin(angle)];
}

/** The ellipse two spreads out from the mean along each axis: most samples land inside it. */
function outline(mx: number, my: number, sx: number, sy: number): [number, number][] {
  const points: [number, number][] = [];
  for (let k = 0; k < OUTLINE; k++) {
    const angle = 2.0 * fmath.PI * k / OUTLINE;
    points.push([mx + 2.0 * sx * fmath.cos(angle), my + 2.0 * sy * fmath.sin(angle)]);
  }
  return points;
}

/** Sample numbers from the highest value to the lowest. Of equal values the earlier sample comes first. */
function bestFirst(values: number[]): number[] {
  const order = [...values.keys()];
  for (let i = 1; i < order.length; i++) {
    let k = i;
    while (k > 0 && values[order[k]] > values[order[k - 1]]) {
      [order[k], order[k - 1]] = [order[k - 1], order[k]];
      k -= 1;
    }
  }
  return order;
}

/** Run the given number of generations. Return the final mean. */
export function crossEntropy(
  plane: TracedPlane, chart: TracedPlot, t: Tracer, hills: Hill[], mean: [number, number],
  spread: [number, number], samples: number, elite: number, smoothing: number, generations: number, prng: Prng,
): [number, number] {
  let [mx, my] = mean;
  let [sx, sy] = spread;
  const centre = plane.add(mx, my, 'mean', 'diamond');
  plane.path('two spreads', outline(mx, my, sx, sy), true, 'frontier');
  let population: number[] = [];

  for (let generation = 1; generation <= generations; generation++) {
    t.set('generation', generation);
    plane.removeAll(population);
    // Sample a generation from the current Gaussian, kept on the map.
    population = [];
    const values: number[] = [];
    for (let s = 0; s < samples; s++) {
      const [zx, zy] = gaussianPair(prng);
      const x = Math.min(Math.max(mx + sx * zx, plane.xMin()), plane.xMax());
      const y = Math.min(Math.max(my + sy * zy, plane.yMin()), plane.yMax());
      population.push(plane.add(x, y));
      values.push(height(hills, x, y));
    }

    // Keep the elite: the best `elite` samples.
    const order = bestFirst(values);
    const chosen = order.slice(0, elite);
    plane.markAll(chosen.map((i) => population[i]), 'done');
    plane.markAll(order.slice(elite).map((i) => population[i]), 'rejected');
    chart.add('best sample', generation, values[order[0]]);

    // Refit: the mean and spread of the elite, blended with the old ones by the smoothing weight.
    let sumX = 0.0;
    let sumY = 0.0;
    for (const i of chosen) {
      sumX += plane.x(population[i]);
      sumY += plane.y(population[i]);
    }
    const fitX = sumX / elite;
    const fitY = sumY / elite;
    let squareX = 0.0;
    let squareY = 0.0;
    for (const i of chosen) {
      const dx = plane.x(population[i]) - fitX;
      const dy = plane.y(population[i]) - fitY;
      squareX += dx * dx;
      squareY += dy * dy;
    }
    mx = smoothing * fitX + (1.0 - smoothing) * mx;
    my = smoothing * fitY + (1.0 - smoothing) * my;
    sx = smoothing * squareRoot(squareX / elite) + (1.0 - smoothing) * sx;
    sy = smoothing * squareRoot(squareY / elite) + (1.0 - smoothing) * sy;
    plane.move(centre, mx, my);
    plane.path('two spreads', outline(mx, my, sx, sy), true, 'frontier');
    t.set('spread x', sx);
    t.set('spread y', sy);
    chart.add('height at the mean', generation, height(hills, mx, my));
  }

  plane.mark(centre, 'path');
  return [mx, my];
}

interface Input {
  hills: Hill[];
  plane: PlaneSpec;
  mean: [number, number];
  spread: [number, number];
  samples: number;
  elite: number;
  smoothing: number;
  generations: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  const hills = input.hills;
  const plane = t.plane('landscape', input.plane);
  plane.setField(33, 33, (x, y) => height(hills, x, y), true);
  t.legend('done', 'Elite');
  t.legend('rejected', 'Not elite');
  t.legend('frontier', 'Two spreads from the mean');
  const chart = t.plot('progress', ['best sample', 'height at the mean'], 'generation', 'height');
  crossEntropy(
    plane, chart, t, hills, [input.mean[0], input.mean[1]], [input.spread[0], input.spread[1]],
    input.samples, input.elite, input.smoothing, input.generations, new Prng(input.seed),
  );
}
