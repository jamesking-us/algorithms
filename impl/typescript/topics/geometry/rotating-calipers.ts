// Rotating calipers: the diameter of a convex polygon, from its antipodal pairs of corners.
import type { PlaneSpec, TracedPlane, Tracer } from '#algoviz';

const REACH = 64; // how many edge lengths a caliper line runs each way: far past the picture

/** Point names: A, B, ..., Z, then A1, B1, ... */
function name(i: number): string {
  const letter = String.fromCharCode(65 + (i % 26));
  return i < 26 ? letter : letter + String(Math.floor(i / 26));
}

/**
 * Twice the signed area of the triangle o, a, b: positive when b is left of the line o -> a.
 *
 * For a fixed o and a it grows with b's distance from that line, so it compares distances
 * without a square root.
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

/** Finds the two corners of a convex polygon that are farthest apart. */
class Calipers {
  plane: TracedPlane;
  t: Tracer;
  best = -1; // the largest squared distance measured so far
  pair: [number, number] = [-1, -1];
  measured = 0;

  constructor(plane: TracedPlane, t: Tracer) {
    this.plane = plane;
    this.t = t;
  }

  /** Measure one antipodal pair, and remember it if it is the farthest so far. */
  measure(a: number, b: number): void {
    const plane = this.plane;
    plane.pair(a, b);
    const squared = distance2(plane, a, b);
    this.measured++;
    this.t.set('pairs measured', this.measured);
    if (squared > this.best) {
      this.best = squared;
      this.pair = [a, b];
      plane.path('farthest pair', [[plane.x(a), plane.y(a)], [plane.x(b), plane.y(b)]], false, 'path');
      this.t.set('best d²', squared);
    }
  }

  /** Draw a line through point `through`, parallel to the edge from i to j. */
  caliper(label: string, through: number, i: number, j: number): void {
    const plane = this.plane;
    const dx = plane.x(j) - plane.x(i);
    const dy = plane.y(j) - plane.y(i);
    const x = plane.x(through);
    const y = plane.y(through);
    plane.path(label, [[x - REACH * dx, y - REACH * dy], [x + REACH * dx, y + REACH * dy]], false, 'pivot');
  }

  /** The corners 0 .. n-1 must be in counter-clockwise order, with no three on one line. */
  diameter(n: number): [number, number] {
    if (n === 2) {
      this.measure(0, 1);
    }
    if (n <= 2) {
      return this.pair;
    }
    const plane = this.plane;
    let j = 2; // the first corner past the edge from 0 to 1
    plane.mark(j, 'active');
    for (let i = 0; i < n; i++) {
      const k = (i + 1) % n;
      // One caliper lies along the edge i -> k. Turn the other round to the corner farthest
      // from that edge: the next corner is farther exactly when its triangle is larger.
      this.caliper('caliper', i, i, k);
      this.caliper('opposite caliper', j, i, k);
      while (cross(plane, i, k, (j + 1) % n) > cross(plane, i, k, j)) {
        plane.mark(j, 'idle');
        j = (j + 1) % n;
        plane.mark(j, 'active');
        this.caliper('opposite caliper', j, i, k);
      }
      // j is antipodal to both ends of the edge: the two calipers touch them.
      this.measure(i, j);
      this.measure(k, j);
    }
    plane.mark(j, 'idle');
    plane.path('caliper', []);
    plane.path('opposite caliper', []);
    return this.pair;
  }
}

interface Input {
  plane: PlaneSpec;
  polygon: [number, number][];
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('plane', input.plane);
  input.polygon.forEach(([x, y], i) => {
    plane.add(x, y, name(i));
  });
  plane.path('polygon', input.polygon.map(([x, y]): [number, number] => [x, y]), true);
  const [a, b] = new Calipers(plane, t).diameter(input.polygon.length);
  if (a >= 0) {
    plane.markAll([a, b], 'path');
  }
}
