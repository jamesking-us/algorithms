// Mean shift: move a window to the mean of the points inside it until it stops; where it stops is a peak of the density.
import { fmath, type PlaneSpec, type TracedPlane, type Tracer } from '#algoviz';

const SIDES = 32;

/** A polygon of SIDES corners standing in for the window's edge. */
function circle(x: number, y: number, radius: number): [number, number][] {
  const corners: [number, number][] = [];
  for (let k = 0; k < SIDES; k++) {
    const angle = (2.0 * fmath.PI * k) / SIDES;
    corners.push([x + radius * fmath.cos(angle), y + radius * fmath.sin(angle)]);
  }
  return corners;
}

/** The density that a flat window climbs: every point within `reach` adds 1 - (distance / reach)². */
function density(xs: number[], ys: number[], reach: number, x: number, y: number): number {
  let total = 0.0;
  for (let i = 0; i < xs.length; i++) {
    const dx = x - xs[i];
    const dy = y - ys[i];
    const closeness = 1.0 - (dx * dx + dy * dy) / (reach * reach);
    if (closeness > 0.0) {
      total += closeness;
    }
  }
  return total;
}

/** The mean of the points within `reach` of (x, y), and how many there are. Distances are compared squared. */
function windowMean(xs: number[], ys: number[], reach: number, x: number, y: number): [number, number, number] {
  let sumX = 0.0;
  let sumY = 0.0;
  let count = 0;
  for (let i = 0; i < xs.length; i++) {
    const dx = xs[i] - x;
    const dy = ys[i] - y;
    if (dx * dx + dy * dy <= reach * reach) {
      sumX += xs[i];
      sumY += ys[i];
      count += 1;
    }
  }
  if (count === 0) {
    return [x, y, 0];
  }
  return [sumX / count, sumY / count, count];
}

/** Climb from every point in turn. Return the number of the peak each point climbs to. */
function meanShift(plane: TracedPlane, t: Tracer, points: number[], reach: number, maxSteps: number): number[] {
  const xs = points.map((p) => plane.x(p));
  const ys = points.map((p) => plane.y(p));
  const peaks: number[] = [];
  const assignment: number[] = [];
  for (let i = 0; i < points.length; i++) {
    plane.mark(points[i], 'active');
    let x = xs[i];
    let y = ys[i];
    const climber = plane.add(x, y, null, 'diamond');
    plane.path('window', circle(x, y, reach), true, 'active');
    plane.path('climb', [[x, y]], false, 'path');
    for (let step = 1; step <= maxSteps; step++) {
      const [nextX, nextY, count] = windowMean(xs, ys, reach, x, y);
      t.set('in window', count);
      if (nextX === x && nextY === y) {
        break; // the window is already centred on the mean of what it holds: a peak
      }
      x = nextX;
      y = nextY;
      plane.move(climber, x, y);
      plane.extend('climb', x, y);
      plane.path('window', circle(x, y, reach), true, 'active');
    }

    // Peaks closer together than half a window are the same peak, reached by different routes.
    let found = -1;
    for (let k = 0; k < peaks.length; k++) {
      const dx = plane.x(peaks[k]) - x;
      const dy = plane.y(peaks[k]) - y;
      if (found < 0 && dx * dx + dy * dy < (reach * reach) / 4.0) {
        found = k;
      }
    }
    if (found < 0) {
      found = peaks.length;
      peaks.push(climber);
      plane.group(climber, found);
      t.set('peaks', peaks.length);
    } else {
      plane.remove(climber);
    }
    plane.mark(points[i], 'idle');
    plane.group(points[i], found);
    assignment.push(found);
  }
  plane.path('window', []);
  plane.path('climb', []);
  return assignment;
}

interface Input {
  plane: PlaneSpec;
  points: [number, number][];
  bandwidth: number;
  relief: boolean;
  max_steps: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('active', 'Window');
  t.legend('path', 'Climb');
  const plane = t.plane('data', input.plane);
  const xs = input.points.map(([x]) => x);
  const ys = input.points.map(([, y]) => y);
  const reach = input.bandwidth;
  plane.setField(31, 31, (x, y) => density(xs, ys, reach, x, y), input.relief);
  const points = xs.map((x, i) => plane.add(x, ys[i]));
  t.set('bandwidth', reach);
  meanShift(plane, t, points, reach, input.max_steps);
}
