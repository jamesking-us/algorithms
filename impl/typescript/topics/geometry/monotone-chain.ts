// Andrew's monotone chain: the convex hull from points sorted by x, as a lower and an upper chain.
import type { PlaneSpec, TracedPlane, Tracer } from '#algoviz';

/** Point names: A, B, ..., Z, then A1, B1, ... */
function name(i: number): string {
  const letter = String.fromCharCode(65 + (i % 26));
  return i < 26 ? letter : letter + String(Math.floor(i / 26));
}

/**
 * Twice the signed area of the triangle o, a, b.
 *
 * Positive when the walk o -> a -> b turns left (counter-clockwise), negative when it turns
 * right, zero when the three points lie on one line.
 */
function cross(plane: TracedPlane, o: number, a: number, b: number): number {
  const ax = plane.x(a) - plane.x(o);
  const ay = plane.y(a) - plane.y(o);
  const bx = plane.x(b) - plane.x(o);
  const by = plane.y(b) - plane.y(o);
  return ax * by - ay * bx;
}

/** The turn test: does the walk a -> b -> c turn left at b? */
function turnsLeft(plane: TracedPlane, t: Tracer, a: number, b: number, c: number): boolean {
  plane.pair(b, c);
  const turn = cross(plane, a, b, c);
  t.set('turn', turn > 0 ? 'left' : turn < 0 ? 'right' : 'straight');
  return turn > 0;
}

/** Where the points are, for drawing a line through them. */
function corners(plane: TracedPlane, points: number[]): [number, number][] {
  return points.map((p): [number, number] => [plane.x(p), plane.y(p)]);
}

/**
 * Walk the points in the given order, keeping only left turns: one half of the hull.
 *
 * A point popped here is ruled out, unless it is in `kept`, the half found before.
 */
function chain(plane: TracedPlane, t: Tracer, order: number[], label: string, kept: number[]): number[] {
  const hull: number[] = []; // a stack: the last element is the top
  for (const p of order) {
    // While the walk does not turn left at the top of the stack, the top is not a corner: pop it.
    while (hull.length >= 2 && !turnsLeft(plane, t, hull[hull.length - 2], hull[hull.length - 1], p)) {
      if (!kept.includes(hull[hull.length - 1])) {
        plane.mark(hull[hull.length - 1], 'rejected');
      }
      hull.pop();
      plane.path(label, corners(plane, hull), false, 'active');
    }
    hull.push(p);
    if (hull.length === 1) {
      plane.path(label, corners(plane, hull), false, 'active');
    } else {
      plane.extend(label, plane.x(p), plane.y(p));
    }
  }
  plane.path(label, corners(plane, hull), false, 'done');
  return hull;
}

/**
 * Return the corners of the convex hull, counter-clockwise from the leftmost point.
 *
 * The points must be distinct.
 */
function monotoneChain(plane: TracedPlane, t: Tracer, points: number[]): number[] {
  // Left to right, and bottom to top where x is the same. Every point has its own place.
  const order = [...points].sort((p, q) => plane.x(p) - plane.x(q) || plane.y(p) - plane.y(q) || p - q);
  plane.path('sorted order', corners(plane, order));
  let hull: number[];
  if (order.length <= 1) {
    hull = order;
  } else {
    // The lower hull, left to right; then the upper hull, right to left.
    const lower = chain(plane, t, order, 'lower hull', []);
    plane.markAll(lower, 'done');
    // Points ruled out below may still be corners of the upper hull.
    const leftOut = order.filter((p) => !lower.includes(p));
    if (leftOut.length > 0) {
      plane.markAll(leftOut, 'idle');
    }
    const upper = chain(plane, t, [...order].reverse(), 'upper hull', lower);
    plane.markAll(upper, 'done');
    // Each chain ends where the other starts: drop the repeats.
    hull = [...lower.slice(0, -1), ...upper.slice(0, -1)];
    plane.path('lower hull', []);
    plane.path('upper hull', []);
  }
  plane.path('sorted order', []);
  plane.path('hull', corners(plane, hull), true, 'done');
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
  monotoneChain(plane, t, points);
}
