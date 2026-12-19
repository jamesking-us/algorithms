// Box-Muller transform: turn two independent uniform random numbers into two independent normal ones.
//
// Read the uniform pair (u1, u2) as a point in polar form: the angle is 2π·u2, a uniform direction, and
// the radius is sqrt(−2 ln u1). That radius makes the squared distance from the origin exponentially
// distributed, which is exactly how far a pair of independent standard normal numbers lies from (0, 0).
import { fmath, Prng, type TracedArray, type TracedPlane, type Tracer } from '#algoviz';

const LOWEST = -3.0; // the histogram counts samples from -3 to 3 in bins of width 0.5
const WIDTH = 0.5;

/** Two independent standard normal numbers from two uniform ones, u1 in (0, 1] and u2 in [0, 1). */
function boxMuller(u1: number, u2: number): [number, number] {
  const radius = Math.sqrt(-2.0 * fmath.log(u1));
  const angle = 2.0 * fmath.PI * u2;
  return [radius * fmath.cos(angle), radius * fmath.sin(angle)];
}

/** Add z to its bin. Return false if it lies outside the bins. */
function count(histogram: TracedArray, z: number): boolean {
  const position = Math.floor((z - LOWEST) / WIDTH);
  if (position < 0 || position >= histogram.size()) {
    return false;
  }
  histogram.set(position, histogram.peek(position) + 1);
  return true;
}

/** Draw `pairs` uniform pairs, transform each and count the results. Return the normal numbers in order. */
function sample(pairs: number, prng: Prng, uniform: TracedPlane, normal: TracedPlane, histogram: TracedArray, t: Tracer): number[] {
  const values: number[] = [];
  let outside = 0;
  for (let p = 0; p < pairs; p++) {
    const u1 = 1.0 - prng.nextDouble(); // nextDouble is in [0, 1); log needs u1 > 0
    const u2 = prng.nextDouble();
    const quarter = Math.floor(u2 * 4.0); // which quarter turn the angle falls in, shown as a colour on both planes
    const before = uniform.add(u1, u2);
    uniform.group(before, quarter);
    const [z0, z1] = boxMuller(u1, u2);
    const after = normal.add(z0, z1);
    normal.group(after, quarter);
    for (const z of [z0, z1]) {
      values.push(z);
      if (!count(histogram, z)) {
        outside++;
      }
    }
  }
  let total = 0.0;
  for (const z of values) {
    total += z;
  }
  const mean = total / values.length;
  let spread = 0.0;
  for (const z of values) {
    spread += (z - mean) * (z - mean);
  }
  t.set('samples', values.length);
  t.set('mean', mean);
  t.set('variance', spread / values.length);
  t.set('outside the bins', outside);
  return values;
}

interface Input {
  pairs: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  const uniform = t.plane('uniform pairs', { x_min: 0, x_max: 1, y_min: 0, y_max: 1, x_label: 'u1', y_label: 'u2' });
  const normal = t.plane('normal pairs', { x_min: -3.5, x_max: 3.5, y_min: -3.5, y_max: 3.5, x_label: 'z0', y_label: 'z1' });
  const histogram = t.array('histogram', new Array<number>(12).fill(0));
  sample(input.pairs, new Prng(input.seed), uniform, normal, histogram, t);
}
