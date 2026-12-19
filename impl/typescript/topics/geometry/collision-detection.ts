// Collision detection between two convex polygons: a quick test on their bounding boxes, then the separating
// axis theorem (SAT) and the Gilbert-Johnson-Keerthi algorithm (GJK).
//
// Two convex shapes are apart exactly when some line separates them, and then one such line is parallel to an
// edge of one of them. SAT projects both polygons onto the normal of every edge: a gap on any axis proves they
// are apart, and if every axis overlaps, the smallest overlap gives the shortest push that separates them.
// GJK asks the same question of the Minkowski difference A - B, the set of all a - b: the shapes meet exactly
// when it contains the origin. It builds a triangle of points of A - B, each found by a support query (the
// point furthest in a direction), always heading towards the origin, until the triangle holds the origin or
// a support point fails to get past it.
import type { TracedGrid, TracedPlane, Tracer } from '#algoviz';

type Point = [number, number];
const MAX_STEPS = 32; // GJK never needs this many steps on the shapes here; it only guards against looping

/** Newton's method from above: each step lands nearer the root, until it stops getting smaller. */
function squareRoot(x: number): number {
  if (x <= 0.0) {
    return 0.0;
  }
  let r = x > 1.0 ? x : 1.0;
  while (true) {
    const nxt = 0.5 * (r + x / r);
    if (nxt >= r) {
      return r;
    }
    r = nxt;
  }
}

function dot(a: Point, b: Point): number {
  return a[0] * b[0] + a[1] * b[1];
}

function cross(a: Point, b: Point): number {
  return a[0] * b[1] - a[1] * b[0];
}

/** The number to two decimal places, written the same way in every language. */
function decimal(value: number): string {
  const hundredths = Math.trunc(Math.abs(value) * 100.0 + 0.5);
  const text = String(Math.floor(hundredths / 100)) + '.' + String(Math.floor((hundredths % 100) / 10))
    + String(hundredths % 10);
  return value < 0.0 && hundredths > 0 ? '-' + text : text;
}

/** The axis-aligned bounding box: least x, least y, greatest x, greatest y. */
function box(poly: Point[]): [number, number, number, number] {
  const xs = poly.map((p) => p[0]);
  const ys = poly.map((p) => p[1]);
  return [Math.min(...xs), Math.min(...ys), Math.max(...xs), Math.max(...ys)];
}

/** The interval the polygon covers along the axis, in units of the axis's length squared. */
function projection(poly: Point[], axis: Point): [number, number] {
  let lo = dot(poly[0], axis);
  let hi = lo;
  for (const p of poly.slice(1)) {
    const d = dot(p, axis);
    lo = Math.min(lo, d);
    hi = Math.max(hi, d);
  }
  return [lo, hi];
}

/**
 * Project both polygons onto every edge normal. Returns null on finding a gap, or else the shortest
 * vector that pushes B out of A (zero length when they only touch).
 */
function sat(a: Point[], b: Point[], shapes: TracedPlane, axes: TracedGrid, reach: number, t: Tracer): Point | null {
  let best: Point | null = null;
  let bestRow = -1;
  let least = 0.0; // the shortest push found so far
  const owners: [string, Point[]][] = [['A', a], ['B', b]];
  for (const [owner, poly] of owners) {
    for (let i = 0; i < poly.length; i++) {
      const p = poly[i];
      const q = poly[(i + 1) % poly.length];
      const axis: Point = [q[1] - p[1], p[0] - q[0]]; // the outward normal of edge p -> q of a counterclockwise polygon
      const length2 = dot(axis, axis);
      const unit = squareRoot(length2);
      const [aLo, aHi] = projection(a, axis);
      const [bLo, bHi] = projection(b, axis);
      // Distances along the axis are the projections divided by the axis's length.
      const row = axes.addRow(`${owner}${i + 1}`);
      axes.setReal(row, 0, aLo / unit);
      axes.setReal(row, 1, aHi / unit);
      axes.setReal(row, 2, bLo / unit);
      axes.setReal(row, 3, bHi / unit);
      // The axis through the origin, across the plane, with each projection drawn along it.
      const stretch = reach / unit;
      shapes.path('axis', [[-axis[0] * stretch, -axis[1] * stretch], [axis[0] * stretch, axis[1] * stretch]]);
      shapes.path('A on axis', [[axis[0] * aLo / length2, axis[1] * aLo / length2],
        [axis[0] * aHi / length2, axis[1] * aHi / length2]], false, 'frontier');
      shapes.path('B on axis', [[axis[0] * bLo / length2, axis[1] * bLo / length2],
        [axis[0] * bHi / length2, axis[1] * bHi / length2]], false, 'tree');
      // B can leave by moving along the axis either way; the shorter way is the overlap.
      const forward = aHi - bLo;
      const backward = bHi - aLo;
      const overlap = Math.min(forward, backward);
      if (overlap < 0.0) {
        axes.setText(row, 4, 'gap');
        axes.mark(row, 4, 'rejected');
        t.note(`Axis ${owner}${i + 1} shows a gap: a line along edge ${owner}${i + 1} separates the shapes`);
        return null;
      }
      const depth = overlap / unit;
      axes.setReal(row, 4, depth);
      if (best === null || depth < least) {
        if (bestRow >= 0) {
          axes.mark(bestRow, 4, 'idle');
        }
        least = depth;
        bestRow = row;
        axes.mark(row, 4, 'path');
        const sign = forward <= backward ? 1.0 : -1.0;
        best = [sign * axis[0] * overlap / length2, sign * axis[1] * overlap / length2];
      }
    }
  }
  shapes.path('axis', []);
  shapes.path('A on axis', []);
  shapes.path('B on axis', []);
  return best;
}

/** The vertex furthest in direction d; ties go to the earlier vertex. */
function support(poly: Point[], d: Point): Point {
  let best = poly[0];
  for (const p of poly.slice(1)) {
    if (dot(p, d) > dot(best, d)) {
      best = p;
    }
  }
  return best;
}

/** Whether the closed polygons meet: does A - B contain the origin? null if it gives up after MAX_STEPS. */
function gjk(a: Point[], b: Point[], diff: TracedPlane, t: Tracer): boolean | null {
  const minkowski = (d: Point): Point => {
    const p = support(a, d);
    const q = support(b, [-d[0], -d[1]]);
    return [p[0] - q[0], p[1] - q[1]];
  };

  let d: Point = [1.0, 0.0];
  let simplex = [minkowski(d)];
  diff.path('simplex', simplex, false, 'active');
  if (simplex[0][0] === 0.0 && simplex[0][1] === 0.0) {
    return true;
  }
  d = [-simplex[0][0], -simplex[0][1]];
  for (let step = 0; step < MAX_STEPS; step++) {
    const last = simplex[simplex.length - 1];
    diff.path('direction', [last, [last[0] + d[0] * 0.5, last[1] + d[1] * 0.5]], false, 'frontier');
    const p = minkowski(d);
    t.set('support', pointText(p));
    if (dot(p, d) < 0.0) {
      diff.path('direction', []);
      t.note('The furthest point of A - B in that direction stops short of the origin: the shapes are apart');
      return false;
    }
    simplex.push(p);
    diff.path('simplex', simplex, simplex.length === 3, 'active');
    if (simplex.length === 2) {
      const [q, p] = simplex;
      const edge: Point = [q[0] - p[0], q[1] - p[1]];
      const toOrigin: Point = [-p[0], -p[1]];
      const turn = cross(edge, toOrigin);
      if (turn === 0.0) { // the origin is on the line through the two points, and between them
        diff.path('direction', []);
        t.note('The origin lies on the segment between the two points: A - B reaches it, so the shapes meet');
        return true;
      }
      d = turn > 0.0 ? [-edge[1], edge[0]] : [edge[1], -edge[0]];
    } else {
      const [c, q, p] = simplex;
      const toOrigin: Point = [-p[0], -p[1]];
      const ab: Point = [q[0] - p[0], q[1] - p[1]];
      const ac: Point = [c[0] - p[0], c[1] - p[1]];
      const abOut: Point = cross(ab, ac) < 0.0 ? [-ab[1], ab[0]] : [ab[1], -ab[0]]; // normal of ab, away from c
      const acOut: Point = cross(ac, ab) < 0.0 ? [-ac[1], ac[0]] : [ac[1], -ac[0]]; // normal of ac, away from q
      if (dot(abOut, toOrigin) > 0.0) {
        simplex = [q, p];
        d = abOut;
      } else if (dot(acOut, toOrigin) > 0.0) {
        simplex = [c, p];
        d = acOut;
      } else {
        diff.path('direction', []);
        t.note('The triangle holds the origin: A - B contains it, so the shapes meet');
        return true;
      }
      diff.path('simplex', simplex, false, 'active');
    }
  }
  return null;
}

function pointText(p: Point): string {
  return '(' + whole(p[0]) + ', ' + whole(p[1]) + ')';
}

function whole(x: number): string {
  return x >= 0.0 ? String(Math.trunc(x)) : '-' + String(Math.trunc(-x));
}

/** The convex hull, counterclockwise (Andrew's monotone chain). */
function hull(points: Point[]): Point[] {
  const sorted = [...points].sort((p, q) => p[0] - q[0] || p[1] - q[1]);
  const pts: Point[] = [];
  for (const p of sorted) {
    if (pts.length === 0 || pts[pts.length - 1][0] !== p[0] || pts[pts.length - 1][1] !== p[1]) {
      pts.push(p);
    }
  }
  if (pts.length < 3) {
    return pts;
  }
  const lower: Point[] = [];
  for (const p of pts) {
    while (lower.length >= 2 && cross([lower[lower.length - 1][0] - lower[lower.length - 2][0],
      lower[lower.length - 1][1] - lower[lower.length - 2][1]],
    [p[0] - lower[lower.length - 2][0], p[1] - lower[lower.length - 2][1]]) <= 0.0) {
      lower.pop();
    }
    lower.push(p);
  }
  const upper: Point[] = [];
  for (const p of [...pts].reverse()) {
    while (upper.length >= 2 && cross([upper[upper.length - 1][0] - upper[upper.length - 2][0],
      upper[upper.length - 1][1] - upper[upper.length - 2][1]],
    [p[0] - upper[upper.length - 2][0], p[1] - upper[upper.length - 2][1]]) <= 0.0) {
      upper.pop();
    }
    upper.push(p);
  }
  return [...lower.slice(0, -1), ...upper.slice(0, -1)];
}

/** A square view around the points and the origin, with a margin. */
function bounds(points: Point[]): [number, number] {
  let lo = 0.0;
  let hi = 0.0;
  for (const [x, y] of points) {
    lo = Math.min(lo, x, y);
    hi = Math.max(hi, x, y);
  }
  return [lo - 2.0, hi + 2.0];
}

interface Input {
  a: Point[];
  b: Point[];
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'A');
  t.legend('tree', 'B');
  t.legend('active', 'Simplex');
  t.legend('path', 'Push-out');
  const a: Point[] = input.a.map((p) => [p[0], p[1]]);
  const b: Point[] = input.b.map((p) => [p[0], p[1]]);
  let [lo, hi] = bounds([...a, ...b]);
  const shapes = t.plane('shapes', { x_min: lo, x_max: hi, y_min: lo, y_max: hi });
  shapes.path('A', a, false, 'frontier', true);
  shapes.path('B', b, false, 'tree', true);

  // Broad phase: boxes are cheap to compare, and boxes that miss each other prove the shapes miss.
  const [ax0, ay0, ax1, ay1] = box(a);
  const [bx0, by0, bx1, by1] = box(b);
  shapes.path('box A', [[ax0, ay0], [ax1, ay0], [ax1, ay1], [ax0, ay1]], true, 'frontier');
  shapes.path('box B', [[bx0, by0], [bx1, by0], [bx1, by1], [bx0, by1]], true, 'tree');
  if (ax1 < bx0 || bx1 < ax0 || ay1 < by0 || by1 < ay0) {
    t.note('The bounding boxes do not overlap: the shapes cannot touch, and no closer test is needed');
    return;
  }
  t.note('The bounding boxes overlap, so look closer');

  const axes = t.table('axes', [], ['A from', 'A to', 'B from', 'B to', 'overlap']);
  const push = sat(a, b, shapes, axes, hi - lo, t);
  if (push !== null) {
    const length2 = dot(push, push);
    if (length2 === 0.0) {
      t.note('Every axis overlaps, the least by nothing: the shapes touch');
    } else {
      const moved: Point[] = b.map((p) => [p[0] + push[0], p[1] + push[1]]);
      shapes.path('push-out', [[0.0, 0.0], push], false, 'path');
      shapes.path('B pushed out', moved, true, 'path');
      t.note(`Every axis overlaps: they collide. Pushing B by (${decimal(push[0])}, ${decimal(push[1])}), `
        + `${decimal(squareRoot(length2))} long, separates them`);
    }
  }

  const all: Point[] = [];
  for (const p of a) {
    for (const q of b) {
      all.push([p[0] - q[0], p[1] - q[1]]);
    }
  }
  const differences = hull(all);
  [lo, hi] = bounds(differences);
  const diff = t.plane('A - B', { x_min: lo, x_max: hi, y_min: lo, y_max: hi });
  diff.path('A - B', differences, false, 'visited', true);
  const origin = diff.add(0.0, 0.0, 'origin', 'diamond');
  diff.mark(origin, 'target');
  t.note('GJK: does A - B contain the origin?');
  const met = gjk(a, b, diff, t);
  t.set('GJK', met === true ? 'meet' : (met === false ? 'apart' : 'no answer'));
}
