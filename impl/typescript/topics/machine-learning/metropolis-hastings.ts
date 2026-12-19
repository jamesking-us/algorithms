// Metropolis-Hastings: draw samples from a distribution known only up to a constant, by a random walk that accepts or rejects each step.
//
// From the current point x, propose a point x' a random step away. If the target density is higher there,
// move. If it is lower, move only with probability density(x') / density(x), and otherwise stay at x and count
// x again. The constant that would make the density integrate to 1 cancels in that ratio, so it is never
// needed. In the long run the walk spends time in each region in proportion to the density there, so a
// histogram of the points it visits takes the target's shape.
import { Prng, fmath, type PlaneSpec, type TracedArray, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

/** The target, up to a constant: a sum of bell curves, each given as [centre, width, height]. */
function density(bumps: number[][], x: number): number {
  let total = 0.0;
  for (const [centre, width, height] of bumps) {
    const d = (x - centre) / width;
    total += height * fmath.exp(-0.5 * d * d);
  }
  return total;
}

/** The histogram bar that x falls in, or -1 if it is off the chart. */
function binOf(plane: TracedPlane, bins: number, x: number): number {
  if (x < plane.xMin() || x >= plane.xMax()) {
    return -1;
  }
  return Math.min(Math.trunc(((x - plane.xMin()) / (plane.xMax() - plane.xMin())) * bins), bins - 1);
}

/** Run the chain for `steps` steps. The first `shown` are drawn one by one, then a summary every `every` steps. */
function sample(
  bumps: number[][],
  plane: TracedPlane,
  histogram: TracedArray,
  chart: TracedPlot,
  t: Tracer,
  start: number,
  stepSize: number,
  steps: number,
  shown: number,
  every: number,
  prng: Prng,
): void {
  const bins = histogram.size();
  const counts = new Array<number>(bins).fill(0);
  let x = start;
  let p = density(bumps, x);
  const current = plane.add(x, p, 'x', 'diamond');
  const proposal = plane.add(x, p, 'proposal');
  let flagged = false; // whether the proposal is drawn as rejected
  let accepted = 0;
  for (let k = 1; k <= steps; k++) {
    // Propose: a random step from a bell curve centred on x, as likely in one direction as the other.
    const candidate = x + prng.nextGaussian() * stepSize;
    const q = density(bumps, candidate);
    if (flagged) {
      plane.mark(proposal, 'idle');
      flagged = false;
    }
    plane.move(proposal, candidate, q);
    // Accept if q >= p, and otherwise with probability q / p: written u * p < q, it needs no division.
    const u = prng.nextDouble();
    if (u * p < q) {
      x = candidate;
      p = q;
      accepted += 1;
      plane.move(current, x, p);
    } else {
      plane.mark(proposal, 'rejected');
      flagged = true;
    }
    // Either way the chain is now at x, and x is counted once more.
    const b = binOf(plane, bins, x);
    if (b >= 0) {
      counts[b] += 1;
      if (k <= shown) {
        histogram.set(b, counts[b]);
      }
    }
    if (k === shown) {
      plane.remove(proposal);
      t.note('From here on the chain runs unseen; the histogram is redrawn every few steps');
    }
    if (k >= shown && (k % every === 0 || k === shown || k === steps)) {
      t.resume();
      for (let i = 0; i < bins; i++) {
        if (histogram.peek(i) !== counts[i]) {
          histogram.set(i, counts[i]);
        }
      }
      if (k > shown) {
        plane.move(current, x, p);
      }
      t.set('step', k);
      t.set('accepted %', Math.floor((accepted * 100) / k));
      chart.add('acceptance', k, accepted / k);
    }
    if (k >= shown) {
      t.pause(); // the chain goes on, but its steps are no longer recorded
    }
  }
  t.resume();
}

interface Input {
  plane: PlaneSpec;
  bumps: number[][];
  bins: number;
  start: number;
  step_size: number;
  steps: number;
  shown: number;
  every: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('rejected', 'Rejected proposal');
  const plane = t.plane('target', input.plane);
  const bumps = input.bumps;
  // Draw the target density as a curve.
  const curve: [number, number][] = [];
  for (let i = 0; i < 61; i++) {
    const x = plane.xMin() + ((plane.xMax() - plane.xMin()) * i) / 60;
    curve.push([x, density(bumps, x)]);
  }
  plane.path('density', curve);
  const histogram = t.array('histogram', new Array<number>(input.bins).fill(0));
  const chart = t.plot('acceptance', ['acceptance'], 'step', 'fraction accepted');
  sample(bumps, plane, histogram, chart, t, input.start, input.step_size, input.steps, input.shown, input.every, new Prng(input.seed));
}
