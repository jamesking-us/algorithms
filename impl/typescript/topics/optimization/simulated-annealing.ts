// Simulated annealing: a random walk that always accepts a rise and, while hot, often accepts a drop.
import { Prng, fmath, type PlaneSpec, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

/** A hill: centre x, centre y, height and width. */
type Hill = [number, number, number, number];

/** The landscape: a sum of smooth hills. This is what the walker tries to raise. */
function height(hills: Hill[], x: number, y: number): number {
  let total = 0.0;
  for (const [cx, cy, tall, wide] of hills) {
    const dx = x - cx;
    const dy = y - cy;
    total += tall * fmath.exp(-(dx * dx + dy * dy) / (2.0 * wide * wide));
  }
  return total;
}

/** Walk for `steps` proposals, cooling after each one. Return the highest position visited. */
export function simulatedAnnealing(
  plane: TracedPlane,
  chart: TracedPlot,
  t: Tracer,
  hills: Hill[],
  start: [number, number],
  spread: number,
  temperature: number,
  cooling: number,
  steps: number,
  prng: Prng,
): [number, number] {
  let [x, y] = start;
  let here = height(hills, x, y);
  const walker = plane.add(x, y, 'walker');
  plane.probe(walker);
  plane.path('trail', [[x, y]]);
  let [bestX, bestY, bestHeight] = [x, y, here];
  t.set('best height', bestHeight);
  chart.add('height', 0, here);
  chart.add('heat', 0, temperature);
  let drops = 0;

  for (let step = 1; step <= steps; step++) {
    // Propose a random position near the walker, kept on the map.
    const newX = Math.min(Math.max(x + prng.nextGaussian() * spread, plane.xMin()), plane.xMax());
    const newY = Math.min(Math.max(y + prng.nextGaussian() * spread, plane.yMin()), plane.yMax());
    const proposal = plane.add(newX, newY, 'proposal');
    plane.probe(proposal);
    const there = height(hills, newX, newY);

    // A rise is always accepted. A drop is accepted with a probability that shrinks
    // as the drop gets deeper and as the temperature falls.
    let accepted = there >= here;
    if (!accepted && prng.nextDouble() < fmath.exp(-(here - there) / temperature)) {
      accepted = true;
      drops++;
      t.set('drops accepted', drops);
    }
    if (accepted) {
      [x, y, here] = [newX, newY, there];
      plane.move(walker, x, y);
      plane.extend('trail', x, y);
    } else {
      plane.mark(proposal, 'rejected');
    }
    plane.remove(proposal);

    if (here > bestHeight) {
      [bestX, bestY, bestHeight] = [x, y, here];
      t.set('best height', bestHeight);
    }
    temperature = temperature * cooling;
    chart.add('height', step, here);
    chart.add('heat', step, temperature);
  }

  // The answer is the best position seen, which need not be where the walker stopped.
  if (here < bestHeight) {
    t.note('Return to the best position seen');
    plane.move(walker, bestX, bestY);
  }
  plane.mark(walker, 'path');
  return [bestX, bestY];
}

interface Input {
  hills: Hill[];
  plane: PlaneSpec;
  start: [number, number];
  spread: number;
  temperature: number;
  cooling: number;
  steps: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  const hills = input.hills;
  const plane = t.plane('landscape', input.plane);
  plane.setField(33, 33, (x, y) => height(hills, x, y), true);
  const chart = t.plot('progress', ['height', 'heat'], 'step', null);
  simulatedAnnealing(
    plane, chart, t, hills, [input.start[0], input.start[1]], input.spread, input.temperature,
    input.cooling, input.steps, new Prng(input.seed),
  );
}
