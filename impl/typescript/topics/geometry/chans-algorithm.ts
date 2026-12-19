// Chan's algorithm: the convex hull in O(n log h) time, for h corners, by guessing h.
//
// Guess that the hull has at most m corners. Split the points into groups of m, find each group's
// hull by Graham scan, and then wrap the whole set as Jarvis march does, but over the small hulls:
// the next corner is the best of one tangent per small hull, and each tangent is found by binary
// search. If m wrapping steps do not get back to the start, the guess was too small: square it.
import type { PlaneSpec, TracedPlane, Tracer } from '#algoviz';

/** Point names: A, B, ..., Z, then A1, B1, ... */
function name(i: number): string {
  const letter = String.fromCharCode(65 + (i % 26));
  return i < 26 ? letter : letter + String(Math.floor(i / 26));
}

/** Twice the signed area of o, a, b: positive when o -> a -> b turns left, zero when they are in line. */
function cross(plane: TracedPlane, o: number, a: number, b: number): number {
  const ax = plane.x(a) - plane.x(o);
  const ay = plane.y(a) - plane.y(o);
  const bx = plane.x(b) - plane.x(o);
  const by = plane.y(b) - plane.y(o);
  return ax * by - ay * bx;
}

function distance2(plane: TracedPlane, a: number, b: number): number {
  const dx = plane.x(b) - plane.x(a);
  const dy = plane.y(b) - plane.y(a);
  return dx * dx + dy * dy;
}

/** The lowest point, the leftmost of those if several are equally low. It is always a corner. */
function lowest(plane: TracedPlane, points: number[]): number {
  let best = points[0];
  for (const p of points.slice(1)) {
    if (plane.y(p) < plane.y(best) || (plane.y(p) === plane.y(best) && plane.x(p) < plane.x(best))) {
      best = p;
    }
  }
  return best;
}

/** The corners of the hull of a few points, counter-clockwise from the lowest (see Graham scan). */
function grahamScan(plane: TracedPlane, points: number[]): number[] {
  const pivot = lowest(plane, points);

  const byAngle = (a: number, b: number): number => {
    const turn = cross(plane, pivot, a, b);
    if (turn !== 0) {
      return turn > 0 ? -1 : 1;
    }
    const near = distance2(plane, pivot, a);
    const far = distance2(plane, pivot, b);
    if (near !== far) {
      return near < far ? -1 : 1;
    }
    return a - b;
  };

  const hull = [pivot];
  for (const p of points.filter((q) => q !== pivot).sort(byAngle)) {
    while (hull.length >= 2 && cross(plane, hull[hull.length - 2], hull[hull.length - 1], p) <= 0) {
      hull.pop();
    }
    hull.push(p);
  }
  return hull;
}

/** Seen from p, is a a better next corner than b? It is if b lies to its left, or in line but nearer. */
function better(plane: TracedPlane, p: number, a: number, b: number): boolean {
  const turn = cross(plane, p, a, b);
  return turn > 0 || (turn === 0 && distance2(plane, p, a) > distance2(plane, p, b));
}

/**
 * The corner q of a small hull with the whole hull to the left of p -> q, by binary search.
 *
 * Walking round the hull, the corners get better (seen from p) up to the tangent and then
 * worse: a single valley. Whether a step from corner i to i+1 goes downhill, together with
 * whether i beats corner 0, says on which side of the tangent i lies.
 */
function tangent(plane: TracedPlane, hull: number[], p: number): number {
  const n = hull.length;
  if (hull.includes(p)) { // p is a corner of this hull: the next corner round is the tangent
    return hull[(hull.indexOf(p) + 1) % n];
  }

  const falls = (i: number): boolean => better(plane, p, hull[(i + 1) % n], hull[i]);

  const startsFalling = falls(0);
  let lo = 1;
  let hi = n; // find the first corner from 1 on that is at or past the tangent; n stands for corner 0
  while (lo < hi) {
    const mid = Math.floor((lo + hi) / 2);
    plane.pair(p, hull[mid]);
    let past: boolean;
    if (startsFalling) {
      past = !(falls(mid) && better(plane, p, hull[mid], hull[0]));
    } else {
      past = !falls(mid) && better(plane, p, hull[mid], hull[0]);
    }
    if (past) {
      hi = mid;
    } else {
      lo = mid + 1;
    }
  }
  return hull[lo % n];
}

/** Return the corners of the convex hull, counter-clockwise from the lowest point. */
function chansAlgorithm(plane: TracedPlane, t: Tracer, points: number[]): number[] {
  const n = points.length;
  const start = lowest(plane, points);
  let m = 4;
  let attempt = 1;
  while (true) {
    m = Math.min(m, n);
    t.set('attempt', attempt);
    t.set('m', m);
    // Split into groups of m points, in input order, and find the hull of each group.
    const groups: number[][] = [];
    for (let k = 0; k < n; k += m) {
      groups.push(points.slice(k, k + m));
    }
    const hulls: number[][] = [];
    plane.markAll(points, 'idle');
    groups.forEach((group, g) => {
      for (const p of group) {
        plane.group(p, g);
      }
      const hull = grahamScan(plane, group);
      hulls.push(hull);
      plane.path(`group ${g}`, hull.map((p): [number, number] => [plane.x(p), plane.y(p)]), true);
      const inside = group.filter((p) => !hull.includes(p));
      if (inside.length > 0) {
        plane.markAll(inside, 'rejected');
      }
    });

    // Wrap: at most m steps, each taking the best of one tangent per small hull.
    const wrap = [start];
    plane.mark(start, 'path');
    plane.path('wrap', [[plane.x(start), plane.y(start)]], false, 'active');
    for (let step = 0; step < m; step++) {
      const here = wrap[wrap.length - 1];
      const candidates = hulls.map((hull) => tangent(plane, hull, here));
      const others = candidates.filter((q) => !wrap.includes(q));
      if (others.length > 0) {
        plane.markAll(others, 'frontier');
      }
      let best = candidates[0];
      for (const q of candidates.slice(1)) {
        if (better(plane, here, q, best)) {
          best = q;
        }
      }
      if (others.length > 0) {
        plane.markAll(others, 'idle');
      }
      if (best === start) {
        for (let g = 0; g < groups.length; g++) {
          plane.path(`group ${g}`, []);
        }
        plane.path('wrap', []);
        plane.path('hull', wrap.map((p): [number, number] => [plane.x(p), plane.y(p)]), true, 'done');
        t.set('corners', wrap.length);
        return wrap;
      }
      wrap.push(best);
      plane.mark(best, 'path');
      plane.extend('wrap', plane.x(best), plane.y(best));
    }

    t.note(`${m} steps and the wrap is still open: the hull has more than ${m} corners`);
    for (let g = 0; g < groups.length; g++) {
      plane.path(`group ${g}`, []);
    }
    m = m * m;
    attempt++;
  }
}

interface Input {
  plane: PlaneSpec;
  points: [number, number][];
}

export function run(input: Input, t: Tracer): void {
  t.legend('rejected', "Inside its group's hull");
  t.legend('frontier', 'Tangent from a group');
  t.legend('path', 'Corner found');
  t.legend('active', 'Wrap so far');
  t.legend('done', 'Convex hull');
  const plane = t.plane('plane', input.plane);
  const points = input.points.map(([x, y], i) => plane.add(x, y, name(i)));
  chansAlgorithm(plane, t, points);
}
