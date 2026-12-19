// Ear clipping: triangulate a simple polygon by cutting off one ear at a time.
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

/** The shoelace formula: positive when the corners run counter-clockwise. */
function twiceArea(plane: TracedPlane, corners: number[]): number {
  let total = 0.0;
  for (let i = 0; i < corners.length; i++) {
    const a = corners[i];
    const b = corners[(i + 1) % corners.length];
    total += plane.x(a) * plane.y(b) - plane.x(b) * plane.y(a);
  }
  return total;
}

/** Is p inside the counter-clockwise triangle a, b, c, or on its boundary? */
function inTriangle(plane: TracedPlane, a: number, b: number, c: number, p: number): boolean {
  return cross(plane, a, b, p) >= 0 && cross(plane, b, c, p) >= 0 && cross(plane, c, a, p) >= 0;
}

/** Where the points are, for drawing a line through them. */
function corners(plane: TracedPlane, points: number[]): [number, number][] {
  return points.map((p): [number, number] => [plane.x(p), plane.y(p)]);
}

/** Can the corner polygon[k] be cut off, along the diagonal between its two neighbours? */
function isEar(plane: TracedPlane, t: Tracer, polygon: number[], k: number): boolean {
  const m = polygon.length;
  const a = polygon[(k + m - 1) % m];
  const b = polygon[k];
  const c = polygon[(k + 1) % m];
  plane.path('candidate', corners(plane, [a, b, c]), true, 'active');
  // The polygon must turn left at b, or the triangle lies outside it.
  if (cross(plane, a, b, c) <= 0) {
    t.set('test', name(b) + ' is a reflex corner');
    return false;
  }
  // No other corner may lie in the triangle. Only a reflex corner can, so only those are tested.
  for (let i = 0; i < m; i++) {
    const v = polygon[i];
    if (v === a || v === b || v === c) {
      continue;
    }
    if (cross(plane, polygon[(i + m - 1) % m], v, polygon[(i + 1) % m]) > 0) {
      continue; // convex
    }
    plane.pair(b, v);
    if (inTriangle(plane, a, b, c, v)) {
      t.set('test', name(v) + ' is inside');
      return false;
    }
  }
  t.set('test', name(b) + ' is an ear');
  return true;
}

/** Return n - 2 triangles that cover the simple polygon with corners 0 .. n-1, in order. */
function earClipping(plane: TracedPlane, t: Tracer, n: number): [number, number, number][] {
  const polygon: number[] = [];
  for (let i = 0; i < n; i++) {
    polygon.push(i);
  }
  if (twiceArea(plane, polygon) < 0) {
    polygon.reverse();
    t.note('The corners run clockwise: walk them the other way, so that the inside is on the left');
  }
  const triangles: [number, number, number][] = [];
  let k = 0;
  let misses = 0; // corners tested since the last ear; a simple polygon always has an ear
  while (polygon.length > 3 && misses < polygon.length) {
    const m = polygon.length;
    plane.mark(polygon[k], 'active');
    if (isEar(plane, t, polygon, k)) {
      const a = polygon[(k + m - 1) % m];
      const b = polygon[k];
      const c = polygon[(k + 1) % m];
      triangles.push([a, b, c]);
      plane.path('triangle ' + name(a) + name(b) + name(c), corners(plane, [a, b, c]), true, 'done');
      plane.mark(b, 'done');
      polygon.splice(k, 1);
      plane.path('polygon', corners(plane, polygon), true);
      t.set('triangles', triangles.length);
      k = k % polygon.length; // go on with the corner after the ear
      misses = 0;
    } else {
      plane.mark(polygon[k], 'idle');
      k = (k + 1) % m;
      misses++;
    }
  }
  plane.path('candidate', []);
  if (polygon.length === 3) {
    const [a, b, c] = polygon;
    triangles.push([a, b, c]);
    plane.path('triangle ' + name(a) + name(b) + name(c), corners(plane, polygon), true, 'done');
    t.set('triangles', triangles.length);
  }
  return triangles;
}

interface Input {
  plane: PlaneSpec;
  polygon: [number, number][];
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Clipped');
  const plane = t.plane('plane', input.plane);
  input.polygon.forEach(([x, y], i) => {
    plane.add(x, y, name(i));
  });
  const n = input.polygon.length;
  const all: number[] = [];
  for (let i = 0; i < n; i++) {
    all.push(i);
  }
  plane.path('polygon', corners(plane, all), true);
  earClipping(plane, t, n);
  plane.path('polygon', corners(plane, all), true);
}
