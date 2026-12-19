// Welzl's algorithm: the smallest circle around a set of points, in expected linear time.
//
// The points are shuffled, then added one at a time. A point outside the circle so far must lie on
// the new circle, which is found by the same method with that point held on the boundary. Every
// decision is exact: coordinates are whole numbers, and "inside the circle" is the sign of an
// integer determinant. The centre and radius are fractions, turned into floating point only to be
// drawn.
import { fmath, Prng, type PlaneSpec, type TracedPlane, type Tracer } from '#algoviz';

const STEPS = 48; // corners of the polygon drawn for a circle
const TURN = 6.283185307179586 / STEPS;

/** A circle around (cx, cy) through (px, py), as a polygon: no square root is needed. */
function circle(cx: number, cy: number, px: number, py: number): [number, number][] {
  const dx = px - cx;
  const dy = py - cy;
  const corners: [number, number][] = [];
  for (let k = 0; k < STEPS; k++) {
    const c = fmath.cos(k * TURN);
    const s = fmath.sin(k * TURN);
    corners.push([cx + (dx * c - dy * s), cy + (dx * s + dy * c)]);
  }
  return corners;
}

/**
 * The circle is kept as the one, two or three points that lie on it.
 *
 * One point: a circle of radius zero. Two: the circle with them at the ends of a diameter.
 * Three: the circle through all of them.
 */
class Welzl {
  plane: TracedPlane;
  t: Tracer;
  xs: number[];
  ys: number[];
  boundary: number[] = [];
  shown = false; // is a circle on screen?

  constructor(plane: TracedPlane, t: Tracer, xs: number[], ys: number[]) {
    this.plane = plane;
    this.t = t;
    this.xs = xs;
    this.ys = ys;
  }

  /** The squared distance between two points. */
  distance2(a: number, b: number): number {
    const dx = this.xs[b] - this.xs[a];
    const dy = this.ys[b] - this.ys[a];
    return dx * dx + dy * dy;
  }

  /** Positive when a, b, c run counter-clockwise, negative when clockwise. */
  orientation(a: number, b: number, c: number): number {
    const xs = this.xs;
    const ys = this.ys;
    return (xs[b] - xs[a]) * (ys[c] - ys[a]) - (ys[b] - ys[a]) * (xs[c] - xs[a]);
  }

  /**
   * Positive when d is inside the circle through a, b, c (counter-clockwise), negative outside.
   *
   * The 3-by-3 determinant of the rows (x - dx, y - dy, (x - dx)^2 + (y - dy)^2).
   */
  inCircle(a: number, b: number, c: number, d: number): number {
    const xs = this.xs;
    const ys = this.ys;
    const adx = xs[a] - xs[d];
    const ady = ys[a] - ys[d];
    const bdx = xs[b] - xs[d];
    const bdy = ys[b] - ys[d];
    const cdx = xs[c] - xs[d];
    const cdy = ys[c] - ys[d];
    const ad = adx * adx + ady * ady;
    const bd = bdx * bdx + bdy * bdy;
    const cd = cdx * cdx + cdy * cdy;
    return adx * (bdy * cd - cdy * bd) - ady * (bdx * cd - cdx * bd) + ad * (bdx * cdy - cdx * bdy);
  }

  /** Is p inside the circle, or on it? */
  contains(p: number): boolean {
    const xs = this.xs;
    const ys = this.ys;
    if (this.boundary.length === 1) {
      const a = this.boundary[0];
      return xs[p] === xs[a] && ys[p] === ys[a];
    }
    if (this.boundary.length === 2) {
      // Inside the circle on the diameter ab exactly when a and b are seen at a right angle or more.
      const [a, b] = this.boundary;
      return (xs[p] - xs[a]) * (xs[p] - xs[b]) + (ys[p] - ys[a]) * (ys[p] - ys[b]) <= 0;
    }
    const [a, b, c] = this.boundary;
    const side = this.inCircle(a, b, c, p);
    return this.orientation(a, b, c) > 0 ? side >= 0 : side <= 0;
  }

  /** Test one point, and show the answer. */
  test(p: number): boolean {
    this.plane.probe(p);
    const inside = this.contains(p);
    this.t.set('test', String(p + 1) + (inside ? ' is inside' : ' is outside'));
    return inside;
  }

  /** Show the circle through the boundary points, and its squared radius. */
  draw(state: string = 'active'): void {
    const xs = this.xs;
    const ys = this.ys;
    const a = this.boundary[0];
    if (this.boundary.length === 1) {
      if (this.shown) {
        this.plane.path('circle', []); // it shrinks to the single point
        this.shown = false;
      }
      this.t.set('radius²', 0);
      return;
    }
    let cx: number;
    let cy: number;
    let radius2: number;
    if (this.boundary.length === 2) {
      const b = this.boundary[1];
      cx = (xs[a] + xs[b]) / 2;
      cy = (ys[a] + ys[b]) / 2;
      radius2 = this.distance2(a, b) / 4;
    } else {
      const b = this.boundary[1];
      const c = this.boundary[2];
      // The circumcentre: two exact fractions, one division each.
      const d = 2 * (xs[a] * (ys[b] - ys[c]) + xs[b] * (ys[c] - ys[a]) + xs[c] * (ys[a] - ys[b]));
      const a2 = xs[a] * xs[a] + ys[a] * ys[a];
      const b2 = xs[b] * xs[b] + ys[b] * ys[b];
      const c2 = xs[c] * xs[c] + ys[c] * ys[c];
      const ux = a2 * (ys[b] - ys[c]) + b2 * (ys[c] - ys[a]) + c2 * (ys[a] - ys[b]);
      const uy = a2 * (xs[c] - xs[b]) + b2 * (xs[a] - xs[c]) + c2 * (xs[b] - xs[a]);
      cx = ux / d;
      cy = uy / d;
      // The radius is |ab| |bc| |ca| / d, so its square is one exact fraction too.
      radius2 = this.distance2(a, b) * this.distance2(b, c) * this.distance2(c, a) / (d * d);
    }
    this.plane.path('circle', circle(cx, cy, xs[a], ys[a]), true, state);
    this.shown = true;
    this.t.set('radius²', radius2);
  }

  /** Return the one, two or three of the points 0 .. n-1 that lie on their smallest circle. */
  solve(n: number): number[] {
    const plane = this.plane;
    this.boundary = [0];
    this.draw();
    plane.mark(0, 'visited');
    for (let i = 1; i < n; i++) {
      if (!this.test(i)) {
        // i is outside the smallest circle of the points before it, so it lies on the
        // smallest circle of them all. Start again with i held on the boundary.
        plane.mark(i, 'pivot');
        this.boundary = [i];
        this.draw();
        for (let j = 0; j < i; j++) {
          if (!this.test(j)) {
            // Now i and j are both on the boundary.
            plane.mark(j, 'pivot');
            this.boundary = [i, j];
            this.draw();
            for (let k = 0; k < j; k++) {
              if (!this.test(k)) {
                // Three points fix the circle.
                this.boundary = [i, j, k];
                this.draw();
              }
            }
            plane.mark(j, 'visited');
          }
        }
      }
      plane.mark(i, 'visited');
    }
    this.draw('done');
    return this.boundary;
  }
}

interface Input {
  plane: PlaneSpec;
  points: [number, number][];
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('pivot', 'Held on the circle');
  t.legend('visited', 'Added');
  // Shuffle first, then number the points in the order they will be added.
  const order = input.points.map((_, i) => i);
  new Prng(input.seed).shuffle(order);
  const plane = t.plane('plane', input.plane);
  const xs: number[] = [];
  const ys: number[] = [];
  order.forEach((i, k) => {
    const [x, y] = input.points[i];
    xs.push(x);
    ys.push(y);
    plane.add(x, y, String(k + 1));
  });
  t.note('The points are shuffled, and numbered in the order they are added');
  const search = new Welzl(plane, t, xs, ys);
  const boundary = search.solve(xs.length);
  plane.markAll(boundary, 'path');
}
