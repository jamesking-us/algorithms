// Hill climbing: keep stepping to the highest neighbouring position until no neighbour is higher.
import { Prng, fmath, type PlaneSpec, type TracedPlane, type Tracer } from '#algoviz';

/** A hill: centre x, centre y, height and width. */
type Hill = [number, number, number, number];

// Where the neighbours of a position lie, in steps: north, east, south and west, then the four diagonals.
const DIRECTIONS = [[0, 1], [1, 0], [0, -1], [-1, 0], [1, 1], [1, -1], [-1, -1], [-1, 1]];

/** The landscape: a sum of smooth hills. This is what the climber tries to raise. */
function height(hills: Hill[], x: number, y: number): number {
  let total = 0.0;
  for (const [cx, cy, tall, wide] of hills) {
    const dx = x - cx;
    const dy = y - cy;
    total += tall * fmath.exp(-(dx * dx + dy * dy) / (2.0 * wide * wide));
  }
  return total;
}

/** Move the climber uphill until it stands on a local maximum. Return the height it reaches. */
function climb(
  plane: TracedPlane, t: Tracer, hills: Hill[], climber: number, trail: string, step: number,
  directions: number,
): number {
  let here = height(hills, plane.x(climber), plane.y(climber));
  while (true) {
    t.set('height', here);
    // Look one step away in each direction and remember the highest neighbour that beats this position.
    let best = -1;
    let bestHeight = here;
    const neighbours: number[] = [];
    for (const [dx, dy] of DIRECTIONS.slice(0, directions)) {
      const x = plane.x(climber) + dx * step;
      const y = plane.y(climber) + dy * step;
      if (x < plane.xMin() || x > plane.xMax() || y < plane.yMin() || y > plane.yMax()) {
        continue; // there is no ground beyond the edge
      }
      const neighbour = plane.add(x, y);
      plane.probe(neighbour);
      neighbours.push(neighbour);
      const there = height(hills, x, y);
      if (there > bestHeight) {
        best = neighbour;
        bestHeight = there;
      }
    }

    if (best === -1) {
      t.note('No neighbour is higher: this is a local maximum');
      plane.removeAll(neighbours);
      return here;
    }
    plane.mark(best, 'active');
    plane.move(climber, plane.x(best), plane.y(best));
    plane.extend(trail, plane.x(best), plane.y(best));
    plane.removeAll(neighbours);
    here = bestHeight;
  }
}

/** Climb from the start, then from `restarts` random places. Return the highest position reached. */
export function hillClimbing(
  plane: TracedPlane, t: Tracer, hills: Hill[], start: [number, number],
  step: number, directions: number, restarts: number, prng: Prng,
): [number, number] {
  let [x, y] = start;
  let best = -1;
  let bestHeight = 0.0;
  for (let attempt = 0; attempt <= restarts; attempt++) {
    if (attempt > 0) {
      // A restart: begin again somewhere chosen at random.
      t.set('climb', attempt + 1);
      x = plane.xMin() + prng.nextDouble() * (plane.xMax() - plane.xMin());
      y = plane.yMin() + prng.nextDouble() * (plane.yMax() - plane.yMin());
    }
    const climber = plane.add(x, y, 'climber');
    plane.probe(climber);
    const trail = attempt === 0 ? 'trail' : `trail ${attempt + 1}`;
    plane.path(trail, [[x, y]]);
    const reached = climb(plane, t, hills, climber, trail, step, directions);

    // Keep whichever climber stands higher: the best so far, or this one.
    if (best === -1 || reached > bestHeight) {
      if (best !== -1) {
        plane.remove(best);
      }
      best = climber;
      bestHeight = reached;
      plane.mark(best, 'done');
    } else {
      plane.remove(climber);
    }
    t.set('best height', bestHeight);
  }

  plane.mark(best, 'path');
  return [plane.x(best), plane.y(best)];
}

interface Input {
  hills: Hill[];
  plane: PlaneSpec;
  start: [number, number];
  step: number;
  directions: number;
  restarts: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  const hills = input.hills;
  const plane = t.plane('landscape', input.plane);
  plane.setField(33, 33, (x, y) => height(hills, x, y), true);
  hillClimbing(
    plane, t, hills, [input.start[0], input.start[1]], input.step, input.directions,
    input.restarts, new Prng(input.seed),
  );
}
