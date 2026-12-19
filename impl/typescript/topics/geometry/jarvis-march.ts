// Jarvis march (gift wrapping): the convex hull of a set of points, found one corner at a time.
import type { PlaneSpec, TracedPlane, Tracer } from '#algoviz';

/** Point names: A, B, ..., Z, then A1, B1, ... */
function name(i: number): string {
  const letter = String.fromCharCode(65 + (i % 26));
  return i < 26 ? letter : letter + String(Math.floor(i / 26));
}

/**
 * Twice the signed area of the triangle o, a, b.
 *
 * Positive when b lies to the left of the line from o through a, negative when it lies to the
 * right, zero when the three points lie on one line.
 */
function cross(plane: TracedPlane, o: number, a: number, b: number): number {
  const ax = plane.x(a) - plane.x(o);
  const ay = plane.y(a) - plane.y(o);
  const bx = plane.x(b) - plane.x(o);
  const by = plane.y(b) - plane.y(o);
  return ax * by - ay * bx;
}

/** The squared distance between two points: enough to tell which of two is farther. */
function distance2(plane: TracedPlane, a: number, b: number): number {
  const dx = plane.x(b) - plane.x(a);
  const dy = plane.y(b) - plane.y(a);
  return dx * dx + dy * dy;
}

/** The leftmost point, and the lowest of those if several are equally far left. It is always a corner. */
function leftmost(plane: TracedPlane, points: number[]): number {
  let best = points[0];
  for (const p of points.slice(1)) {
    if (plane.x(p) < plane.x(best) || (plane.x(p) === plane.x(best) && plane.y(p) < plane.y(best))) {
      best = p;
    }
  }
  return best;
}

/** The two ends of the segment from a to b, for drawing it. */
function edge(plane: TracedPlane, a: number, b: number): [number, number][] {
  return [[plane.x(a), plane.y(a)], [plane.x(b), plane.y(b)]];
}

/**
 * Return the corners of the convex hull, counter-clockwise from the leftmost point.
 *
 * The points must be distinct.
 */
function jarvisMarch(plane: TracedPlane, t: Tracer, points: number[]): number[] {
  const start = leftmost(plane, points);
  const hull = [start];
  plane.mark(start, 'done');
  plane.path('hull', [[plane.x(start), plane.y(start)]], false, 'done');
  let tests = 0;
  let current = start;
  while (points.length > 1) {
    // Guess any other point, then let every point to the right of the guessed edge replace the guess.
    let candidate = points[0] !== current ? points[0] : points[1];
    plane.path('candidate edge', edge(plane, current, candidate), false, 'active');
    for (const q of points) {
      if (q === current || q === candidate) {
        continue;
      }
      plane.pair(candidate, q);
      const turn = cross(plane, current, candidate, q);
      tests++;
      // On the same line the farther point wins: the nearer one is on the edge, not a corner.
      const farther = distance2(plane, current, q) > distance2(plane, current, candidate);
      if (turn < 0 || (turn === 0 && farther)) {
        candidate = q;
        plane.path('candidate edge', edge(plane, current, candidate), false, 'active');
      }
    }
    // Nothing lies to the right of this edge, so it is an edge of the hull.
    t.set('turn tests', tests);
    plane.extend('hull', plane.x(candidate), plane.y(candidate));
    if (candidate === start) {
      break; // wrapped all the way round
    }
    hull.push(candidate);
    plane.mark(candidate, 'done');
    current = candidate;
  }
  plane.path('candidate edge', []);
  t.set('corners', hull.length);
  return hull;
}

interface Input {
  plane: PlaneSpec;
  points: [number, number][];
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('plane', input.plane);
  const points = input.points.map(([x, y], i) => plane.add(x, y, name(i)));
  jarvisMarch(plane, t, points);
}
