// Delaunay triangulation by Bowyer-Watson, then the Voronoi diagram as its dual.
//
// The tests that decide anything are exact: coordinates are whole numbers and the in-circle
// test is an integer determinant. Circumcentres are fractions, and are turned into floating
// point only to be drawn.
import { fmath, type PlaneSpec, type TracedPlane, type Tracer } from '#algoviz';

// A triangle far larger than the picture that holds every point (0..60): its corners lie
// far outside the plane, so the edges that reach them leave the picture.
const SUPER: [number, number][] = [[-9973, -10007], [10039, -9967], [31, 10009]];
const STEPS = 48; // corners of the polygon drawn for a circle
const TURN = 6.283185307179586 / STEPS;

/** Point names: A, B, ..., Z, then A1, B1, ... */
function name(i: number): string {
  const letter = String.fromCharCode(65 + (i % 26));
  return i < 26 ? letter : letter + String(Math.floor(i / 26));
}

/**
 * Positive when d is inside the circle through a, b, c (counter-clockwise), negative outside.
 *
 * The 3-by-3 determinant of the rows (x - dx, y - dy, (x - dx)^2 + (y - dy)^2). With a corner of the
 * super-triangle its terms pass 2^53, so it is worked out in bigints.
 */
function inCircle(ax: number, ay: number, bx: number, by: number, cx: number, cy: number, dx: number, dy: number): bigint {
  const adx = BigInt(ax - dx);
  const ady = BigInt(ay - dy);
  const bdx = BigInt(bx - dx);
  const bdy = BigInt(by - dy);
  const cdx = BigInt(cx - dx);
  const cdy = BigInt(cy - dy);
  const ad = adx * adx + ady * ady;
  const bd = bdx * bdx + bdy * bdy;
  const cd = cdx * cdx + cdy * cdy;
  return adx * (bdy * cd - cdy * bd) - ady * (bdx * cd - cdx * bd) + ad * (bdx * cdy - cdx * bdy);
}

/** The centre of the circle through a, b and c: two exact fractions, one division each. */
function circumcentre(ax: number, ay: number, bx: number, by: number, cx: number, cy: number): [number, number] {
  const d = 2 * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by));
  const a2 = ax * ax + ay * ay;
  const b2 = bx * bx + by * by;
  const c2 = cx * cx + cy * cy;
  const ux = a2 * (by - cy) + b2 * (cy - ay) + c2 * (ay - by);
  const uy = a2 * (cx - bx) + b2 * (ax - cx) + c2 * (bx - ax);
  return [ux / d, uy / d];
}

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
 * Triangles are lists [a, b, c] of vertex numbers in counter-clockwise order. Vertices
 * 0 .. n-1 are the points; n, n+1 and n+2 are the corners of the super-triangle.
 */
class Delaunay {
  t: Tracer;
  plane: TracedPlane;
  n: number;
  xs: number[];
  ys: number[];
  triangles: number[][] = [];
  drawn = new Set<string>(); // the edges on screen, as "a b"
  fan: [number, number][] = []; // the edges made by the last insertion
  tests = 0;

  constructor(t: Tracer, plane: TracedPlane, xs: number[], ys: number[]) {
    this.t = t;
    this.plane = plane;
    this.n = xs.length;
    this.xs = [...xs, ...SUPER.map((corner) => corner[0])];
    this.ys = [...ys, ...SUPER.map((corner) => corner[1])];
  }

  isSuper(v: number): boolean {
    return v >= this.n;
  }

  // -- drawing edges -------------------------------------------------------------

  drawEdge(u: number, v: number, state: string | null): void {
    const a = Math.min(u, v);
    const b = Math.max(u, v);
    if (this.isSuper(a)) {
      return; // both ends are far outside the picture
    }
    this.drawn.add(`${a} ${b}`);
    this.plane.path(`edge ${a} ${b}`, [[this.xs[a], this.ys[a]], [this.xs[b], this.ys[b]]], false, state);
  }

  eraseEdge(u: number, v: number): void {
    const a = Math.min(u, v);
    const b = Math.max(u, v);
    if (this.drawn.has(`${a} ${b}`)) {
      this.drawn.delete(`${a} ${b}`);
      this.plane.path(`edge ${a} ${b}`, []);
    }
  }

  // -- Bowyer-Watson -------------------------------------------------------------

  triangulate(): number[][] {
    const n = this.n;
    this.triangles.push([n, n + 1, n + 2]);
    this.t.note('Start with one huge triangle around every point; its corners are far outside the picture');
    for (let p = 0; p < n; p++) {
      this.insert(p);
    }
    this.removeSuper();
    return this.triangles;
  }

  /** Is point p strictly inside the circle through the triangle's corners? */
  contains(triangle: number[], p: number): boolean {
    const [a, b, c] = triangle;
    return inCircle(this.xs[a], this.ys[a], this.xs[b], this.ys[b], this.xs[c], this.ys[c],
      this.xs[p], this.ys[p]) > 0n;
  }

  /** Remove every triangle whose circle holds p, then join p to the edge of the hole. */
  insert(p: number): void {
    for (const [u, v] of this.fan) {
      this.drawEdge(u, v, null);
    }
    this.fan = [];
    this.plane.mark(p, 'active');

    const bad: number[][] = [];
    const kept: number[][] = [];
    for (const triangle of this.triangles) {
      this.tests++;
      if (this.contains(triangle, p)) {
        bad.push(triangle);
      } else {
        kept.push(triangle);
      }
    }
    this.t.set('in-circle tests', this.tests);
    this.t.set('cavity triangles', bad.length);
    let circles = 0;
    for (const [a, b, c] of bad) {
      if (!(this.isSuper(a) || this.isSuper(b) || this.isSuper(c))) {
        const [centreX, centreY] = circumcentre(this.xs[a], this.ys[a], this.xs[b], this.ys[b],
          this.xs[c], this.ys[c]);
        this.plane.path(`circle ${circles}`, circle(centreX, centreY, this.xs[a], this.ys[a]), true, 'rejected');
        circles++;
      }
    }

    // The hole's edge: edges of bad triangles that no other bad triangle shares. A shared
    // edge is inside the hole, and goes.
    const boundary: [number, number][] = [];
    bad.forEach((triangle, i) => {
      for (let k = 0; k < 3; k++) {
        const u = triangle[k];
        const v = triangle[(k + 1) % 3];
        let shared = false;
        bad.forEach((other, j) => {
          if (j !== i && this.hasEdge(other, v, u)) {
            shared = true;
          }
        });
        if (!shared) {
          boundary.push([u, v]);
        } else if (u < v) {
          this.eraseEdge(u, v);
        }
      }
    });
    this.triangles = kept;
    for (const [u, v] of boundary) {
      this.triangles.push([u, v, p]);
      this.drawEdge(p, u, 'active');
      this.fan.push([p, u]);
    }
    for (let k = 0; k < circles; k++) {
      this.plane.path(`circle ${k}`, []);
    }
    this.plane.mark(p, 'visited');
    this.t.set('triangles', this.triangles.length);
  }

  /** Does the triangle have the directed edge u -> v? */
  hasEdge(triangle: number[], u: number, v: number): boolean {
    for (let k = 0; k < 3; k++) {
      if (triangle[k] === u && triangle[(k + 1) % 3] === v) {
        return true;
      }
    }
    return false;
  }

  /** Drop every triangle that uses a corner of the super-triangle: what is left is the triangulation. */
  removeSuper(): void {
    for (const [u, v] of this.fan) {
      this.drawEdge(u, v, null);
    }
    this.fan = [];
    this.t.note('Drop every triangle that uses a corner of the huge triangle');
    const kept: number[][] = [];
    for (const triangle of this.triangles) {
      if (triangle.some((v) => this.isSuper(v))) {
        for (let k = 0; k < 3; k++) {
          const u = triangle[k];
          const v = triangle[(k + 1) % 3];
          if (this.isSuper(u) || this.isSuper(v)) {
            this.eraseEdge(u, v); // an edge between two points stays: it is on the hull
          }
        }
      } else {
        kept.push(triangle);
      }
    }
    this.triangles = kept;
    this.t.set('triangles', this.triangles.length);
    const points: number[] = [];
    for (let i = 0; i < this.n; i++) {
      points.push(i);
    }
    this.plane.markAll(points, 'done');
  }

  // -- Voronoi -------------------------------------------------------------------

  /**
   * Each triangle's circumcentre is a Voronoi vertex. Join the centres of triangles that
   * share an edge; an edge on the hull gets a ray outwards instead.
   */
  voronoi(): void {
    this.t.note('The Voronoi diagram: join the circumcentres of every two triangles that share an edge');
    const centres: [number, number][] = [];
    for (const [a, b, c] of this.triangles) {
      const centre = circumcentre(this.xs[a], this.ys[a], this.xs[b], this.ys[b], this.xs[c], this.ys[c]);
      centres.push(centre);
      const [x, y] = centre;
      if (this.plane.xMin() <= x && x <= this.plane.xMax() && this.plane.yMin() <= y && y <= this.plane.yMax()) {
        this.plane.add(x, y, null, 'diamond');
      }
    }
    let rays = 0;
    this.triangles.forEach((triangle, i) => {
      for (let k = 0; k < 3; k++) {
        const u = triangle[k];
        const v = triangle[(k + 1) % 3];
        let neighbour = -1;
        this.triangles.forEach((other, j) => {
          if (this.hasEdge(other, v, u)) {
            neighbour = j;
          }
        });
        if (neighbour > i) {
          this.plane.path(`voronoi ${i} ${neighbour}`, [centres[i], centres[neighbour]], false, 'path');
        } else if (neighbour < 0) {
          // A hull edge: the cell boundary runs out to the right of u -> v, for ever.
          const outX = centres[i][0] + 100.0 * (this.ys[v] - this.ys[u]);
          const outY = centres[i][1] - 100.0 * (this.xs[v] - this.xs[u]);
          this.plane.path(`ray ${rays}`, [centres[i], [outX, outY]], false, 'path');
          rays++;
        }
      }
    });
  }
}

interface Input {
  plane: PlaneSpec;
  points: [number, number][];
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('plane', input.plane);
  const xs = input.points.map((p) => p[0]);
  const ys = input.points.map((p) => p[1]);
  for (let i = 0; i < xs.length; i++) {
    plane.add(xs[i], ys[i], name(i));
  }
  const delaunay = new Delaunay(t, plane, xs, ys);
  delaunay.triangulate();
  delaunay.voronoi();
}
