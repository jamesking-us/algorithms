// Graham scan: the convex hull of a set of points, by sorting them around a pivot and scanning.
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

/** The squared distance between two points: enough to tell which of two is nearer. */
function distance2(plane: TracedPlane, a: number, b: number): number {
  const dx = plane.x(b) - plane.x(a);
  const dy = plane.y(b) - plane.y(a);
  return dx * dx + dy * dy;
}

/** The lowest point, and the leftmost of those if several are equally low. It is always a corner. */
function lowest(plane: TracedPlane, points: number[]): number {
  let best = points[0];
  for (const p of points.slice(1)) {
    if (plane.y(p) < plane.y(best) || (plane.y(p) === plane.y(best) && plane.x(p) < plane.x(best))) {
      best = p;
    }
  }
  return best;
}

/**
 * Order two points by the direction in which the pivot sees them, counter-clockwise.
 *
 * No angle is computed: a comes first exactly when pivot -> a -> b turns left.
 */
function byAngle(plane: TracedPlane, pivot: number, a: number, b: number): number {
  const turn = cross(plane, pivot, a, b);
  if (turn !== 0) {
    return turn > 0 ? -1 : 1;
  }
  // The same direction: the nearer one first, so that the scan meets the farther one later.
  const near = distance2(plane, pivot, a);
  const far = distance2(plane, pivot, b);
  if (near !== far) {
    return near < far ? -1 : 1;
  }
  return a - b;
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

/** Return the corners of the convex hull, counter-clockwise from the lowest point. */
function grahamScan(plane: TracedPlane, t: Tracer, points: number[]): number[] {
  const pivot = lowest(plane, points);
  plane.mark(pivot, 'pivot');
  const others = points.filter((p) => p !== pivot);
  const order = [pivot, ...others.sort((a, b) => byAngle(plane, pivot, a, b))];
  plane.path('sorted order', corners(plane, order), true);

  const hull = [pivot]; // a stack: the last element is the top
  plane.path('hull', corners(plane, hull), false, 'active');
  for (const p of order.slice(1)) {
    // While the walk does not turn left at the top of the stack, the top is not a corner: pop it.
    while (hull.length >= 2 && !turnsLeft(plane, t, hull[hull.length - 2], hull[hull.length - 1], p)) {
      plane.mark(hull[hull.length - 1], 'rejected');
      hull.pop();
      plane.path('hull', corners(plane, hull), false, 'active');
    }
    hull.push(p);
    plane.extend('hull', plane.x(p), plane.y(p));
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
  grahamScan(plane, t, points);
}
