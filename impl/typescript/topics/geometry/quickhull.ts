// Quickhull: the convex hull by divide and conquer, splitting at the point farthest from a line.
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

/** How far r lies in the direction from p to q, times the length of pq: a dot product. */
function along(plane: TracedPlane, p: number, q: number, r: number): number {
  return (plane.x(r) - plane.x(p)) * (plane.x(q) - plane.x(p)) + (plane.y(r) - plane.y(p)) * (plane.y(q) - plane.y(p));
}

/** The points strictly to the right of the line from p to q. */
function rightOf(plane: TracedPlane, p: number, q: number, points: number[]): number[] {
  return points.filter((r) => cross(plane, p, q, r) < 0);
}

/** Where the points are, for drawing a line through them. */
function corners(plane: TracedPlane, points: number[]): [number, number][] {
  return points.map((p): [number, number] => [plane.x(p), plane.y(p)]);
}

/** Builds the hull as a counter-clockwise list of corners, inserting each new corner where it belongs. */
class Quickhull {
  plane: TracedPlane;
  t: Tracer;
  hull: number[] = [];
  discarded = 0;

  constructor(plane: TracedPlane, t: Tracer) {
    this.plane = plane;
    this.t = t;
  }

  /** Find the corners between p and q. `outside` holds the points right of p -> q, beyond the hull so far. */
  find(p: number, q: number, outside: number[]): void {
    if (outside.length === 0) {
      return; // p -> q is an edge of the hull
    }
    const plane = this.plane;
    this.t.enter('find', { p: name(p), q: name(q) });
    plane.path('dividing line', corners(plane, [p, q]), false, 'pivot');
    // The point farthest from the line. The cross product is its distance times |pq|, so no
    // square root is needed. On a tie, the one nearer p: a corner, not a point between two.
    let far = outside[0];
    for (const r of outside.slice(1)) {
      plane.pair(far, r);
      const gain = cross(plane, q, p, r) - cross(plane, q, p, far);
      if (gain > 0 || (gain === 0 && along(plane, p, q, r) < along(plane, p, q, far))) {
        far = r;
      }
    }
    plane.mark(far, 'done');
    this.hull.splice(this.hull.indexOf(p) + 1, 0, far);
    plane.path('hull', corners(plane, this.hull), true, 'active');

    // Nothing inside the triangle p, far, q can be a corner. Everything else lies beyond one
    // of its two outer sides, and is searched from that side.
    plane.path('triangle', corners(plane, [p, far, q]), true, 'frontier');
    const first = rightOf(plane, p, far, outside);
    const second = rightOf(plane, far, q, outside);
    const inside = outside.filter((r) => r !== far && !first.includes(r) && !second.includes(r));
    if (inside.length > 0) {
      plane.markAll(inside, 'rejected');
      this.discarded += inside.length;
      this.t.set('discarded', this.discarded);
    }
    plane.path('triangle', []);
    this.find(p, far, first);
    this.find(far, q, second);
    this.t.exit();
  }
}

/**
 * Return the corners of the convex hull, counter-clockwise from the leftmost point.
 *
 * The points must be distinct.
 */
function quickhull(plane: TracedPlane, t: Tracer, points: number[]): number[] {
  // The leftmost and the rightmost point (the lowest and the highest on a tie) are corners.
  const before = (p: number, q: number): boolean =>
    plane.x(p) < plane.x(q) || (plane.x(p) === plane.x(q) && plane.y(p) < plane.y(q));
  let a = points[0];
  let b = points[0];
  for (const p of points.slice(1)) {
    if (before(p, a)) {
      a = p;
    }
    if (before(b, p)) {
      b = p;
    }
  }
  const search = new Quickhull(plane, t);
  search.hull = [a];
  plane.mark(a, 'done');
  if (b !== a) {
    search.hull.push(b);
    plane.mark(b, 'done');
    plane.path('hull', corners(plane, search.hull), true, 'active');
    // The line from a to b splits the rest: below it, then above it on the way back.
    const below = rightOf(plane, a, b, points);
    const above = rightOf(plane, b, a, points);
    const between = points.filter((r) => r !== a && r !== b && !below.includes(r) && !above.includes(r));
    if (between.length > 0) {
      plane.markAll(between, 'rejected'); // on the line itself, between two corners
      search.discarded = between.length;
      t.set('discarded', search.discarded);
    }
    search.find(a, b, below);
    search.find(b, a, above);
    plane.path('dividing line', []);
  }
  plane.path('hull', corners(plane, search.hull), true, 'done');
  t.set('corners', search.hull.length);
  return search.hull;
}

interface Input {
  plane: PlaneSpec;
  points: [number, number][];
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('plane', input.plane);
  const points = input.points.map(([x, y], i) => plane.add(x, y, name(i)));
  quickhull(plane, t, points);
}
