// Particle swarm: particles fly over a landscape, each drawn to its own best find and to the swarm's.
import { Prng, fmath, type PlaneSpec, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

/** A hill: centre x, centre y, height and width. */
type Hill = [number, number, number, number];

/** The landscape: a sum of smooth hills. This is what the swarm tries to raise. */
function height(hills: Hill[], x: number, y: number): number {
  let total = 0.0;
  for (const [cx, cy, tall, wide] of hills) {
    const dx = x - cx;
    const dy = y - cy;
    total += tall * fmath.exp(-(dx * dx + dy * dy) / (2.0 * wide * wide));
  }
  return total;
}

/** Return the best position any particle visited. */
export function particleSwarm(
  plane: TracedPlane, chart: TracedPlot, t: Tracer, hills: Hill[], size: number, iterations: number,
  inertia: number, cognitive: number, social: number, prng: Prng,
): [number, number] {
  const particles: number[] = [];
  const vx = new Array<number>(size).fill(0.0);
  const vy = new Array<number>(size).fill(0.0);
  // Each particle remembers the best place it has been. The leader is the particle whose
  // memory is the highest of all, so its memory is the swarm's best.
  const bestX: number[] = [];
  const bestY: number[] = [];
  const bestHeight: number[] = [];
  let leader = 0;
  let total = 0.0;
  for (let i = 0; i < size; i++) {
    const x = plane.xMin() + prng.nextDouble() * (plane.xMax() - plane.xMin());
    const y = plane.yMin() + prng.nextDouble() * (plane.yMax() - plane.yMin());
    const particle = plane.add(x, y);
    plane.probe(particle);
    particles.push(particle);
    bestX.push(x);
    bestY.push(y);
    bestHeight.push(height(hills, x, y));
    total += bestHeight[i];
    if (bestHeight[i] > bestHeight[leader]) {
      leader = i;
    }
  }
  plane.mark(particles[leader], 'active');
  const best = plane.add(bestX[leader], bestY[leader], 'best', 'diamond');
  chart.add('best', 0, bestHeight[leader]);
  chart.add('mean', 0, total / size);

  for (let iteration = 1; iteration <= iterations; iteration++) {
    t.set('iteration', iteration);
    total = 0.0;
    for (let i = 0; i < size; i++) {
      let x = plane.x(particles[i]);
      let y = plane.y(particles[i]);
      // New velocity: some of the old one, plus a random pull towards the particle's
      // own best place, plus a random pull towards the swarm's best place.
      let own = prng.nextDouble();
      let swarm = prng.nextDouble();
      vx[i] = inertia * vx[i]
        + cognitive * own * (bestX[i] - x)
        + social * swarm * (bestX[leader] - x);
      own = prng.nextDouble();
      swarm = prng.nextDouble();
      vy[i] = inertia * vy[i]
        + cognitive * own * (bestY[i] - y)
        + social * swarm * (bestY[leader] - y);
      // Move, staying on the map.
      x = Math.min(Math.max(x + vx[i], plane.xMin()), plane.xMax());
      y = Math.min(Math.max(y + vy[i], plane.yMin()), plane.yMax());
      plane.move(particles[i], x, y);
      plane.probe(particles[i]);
      const here = height(hills, x, y);
      total += here;

      if (here > bestHeight[i]) {
        bestX[i] = x;
        bestY[i] = y;
        bestHeight[i] = here;
        if (here > bestHeight[leader]) {
          // Another particle has beaten the swarm's best: it becomes the leader.
          plane.mark(particles[leader], 'idle');
          leader = i;
          plane.mark(particles[leader], 'active');
        }
        if (i === leader) {
          plane.move(best, x, y);
        }
      }
    }
    chart.add('best', iteration, bestHeight[leader]);
    chart.add('mean', iteration, total / size);
  }

  plane.mark(best, 'path');
  return [bestX[leader], bestY[leader]];
}

interface Input {
  hills: Hill[];
  plane: PlaneSpec;
  particles: number;
  iterations: number;
  inertia: number;
  cognitive: number;
  social: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  const hills = input.hills;
  const plane = t.plane('landscape', input.plane);
  plane.setField(33, 33, (x, y) => height(hills, x, y), true);
  const chart = t.plot('height', ['best', 'mean'], 'iteration', 'height');
  particleSwarm(
    plane, chart, t, hills, input.particles, input.iterations, input.inertia, input.cognitive,
    input.social, new Prng(input.seed),
  );
}
