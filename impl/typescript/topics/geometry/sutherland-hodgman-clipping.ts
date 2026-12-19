// Sutherland-Hodgman polygon clipping: cut a polygon down to the part inside a convex window.
//
// Clip against one edge of the window at a time. Each pass walks round the polygon and keeps the
// part on the inner side of that one line: a vertex inside is kept, and where an edge crosses the
// line a new vertex is made at the crossing. The output of one pass is the input of the next.
import type { PlaneSpec, TracedPlane, Tracer } from '#algoviz';

const FAR = 100.0; // how far to extend a window edge each way, to draw the whole line it lies on

/** Positive when p is left of the directed line a -> b, negative when right, zero when on it. */
function cross(ax: number, ay: number, bx: number, by: number, px: number, py: number): number {
  return (bx - ax) * (py - ay) - (by - ay) * (px - ax);
}

/** The polygon's vertices by name, for the variables panel. */
function names(labels: string[], polygon: number[]): string {
  return polygon.length > 0 ? polygon.map((p) => labels[p]).join(' ') : '(empty)';
}

function positions(plane: TracedPlane, polygon: number[]): [number, number][] {
  return polygon.map((p): [number, number] => [plane.x(p), plane.y(p)]);
}

/** Add point p to the end of this pass's output, and to the line drawn through it. */
function keep(plane: TracedPlane, t: Tracer, labels: string[], output: number[], p: number): void {
  output.push(p);
  if (output.length === 1) {
    plane.path('output', [[plane.x(p), plane.y(p)]], false, 'tree');
  } else {
    plane.extend('output', plane.x(p), plane.y(p));
  }
  t.set('output', names(labels, output));
}

/**
 * Keep the part of the polygon left of the line a -> b. Returns the new polygon's vertices.
 *
 * `labels` names every point so far; the first `corners` are the polygon's own corners and
 * the rest are crossings, numbered from 1.
 */
function clipPass(
  plane: TracedPlane,
  t: Tracer,
  labels: string[],
  corners: number,
  polygon: number[],
  ax: number,
  ay: number,
  bx: number,
  by: number,
): number[] {
  const output: number[] = [];
  let s = polygon[polygon.length - 1];
  for (const e of polygon) {
    plane.pair(s, e);
    const sSide = cross(ax, ay, bx, by, plane.x(s), plane.y(s));
    const eSide = cross(ax, ay, bx, by, plane.x(e), plane.y(e));
    if ((sSide >= 0) !== (eSide >= 0)) {
      // The edge s -> e crosses the line: make a vertex where it does.
      const x = plane.x(s) + (plane.x(e) - plane.x(s)) * sSide / (sSide - eSide);
      const y = plane.y(s) + (plane.y(e) - plane.y(s)) * sSide / (sSide - eSide);
      labels.push(String(labels.length - corners + 1));
      const crossing = plane.add(x, y, labels[labels.length - 1], 'diamond');
      keep(plane, t, labels, output, crossing);
    }
    if (eSide >= 0) { // e is inside, or on the line: keep it
      plane.mark(e, 'done');
      keep(plane, t, labels, output, e);
    } else {
      plane.mark(e, 'rejected');
    }
    s = e;
  }
  return output;
}

/** Clip the polygon against each edge of the convex window, given counter-clockwise. Returns what is left. */
function sutherlandHodgman(
  plane: TracedPlane, t: Tracer, labels: string[], polygon: number[], window: [number, number][],
): number[] {
  const corners = labels.length;
  for (let i = 0; i < window.length; i++) {
    const [ax, ay] = window[i];
    const [bx, by] = window[(i + 1) % window.length];
    const farA: [number, number] = [ax - FAR * (bx - ax), ay - FAR * (by - ay)];
    const farB: [number, number] = [bx + FAR * (bx - ax), by + FAR * (by - ay)];
    plane.path('clip line', [farA, farB], false, 'pivot');
    t.set('input', names(labels, polygon));
    t.set('output', names(labels, []));
    polygon = clipPass(plane, t, labels, corners, polygon, ax, ay, bx, by);
    plane.path('output', []);
    if (polygon.length === 0) {
      plane.path('polygon', []);
      t.note('Nothing is left: the polygon and the window do not overlap.');
      break;
    }
    plane.path('polygon', positions(plane, polygon), true, 'active');
  }
  plane.path('clip line', []);
  if (polygon.length > 0) {
    plane.path('polygon', positions(plane, polygon), true, 'done');
  }
  return polygon;
}

interface Input {
  plane: PlaneSpec;
  window: [number, number][];
  polygon: [number, number][];
}

export function run(input: Input, t: Tracer): void {
  t.legend('target', 'Window');
  t.legend('pivot', 'Clip line');
  t.legend('active', 'Polygon');
  t.legend('tree', 'Output of this pass');
  t.legend('done', 'Inside');
  t.legend('rejected', 'Outside');
  const plane = t.plane('plane', input.plane);
  const window = input.window.map(([x, y]): [number, number] => [x, y]);
  plane.path('window', window, true, 'target');
  const labels = input.polygon.map((_, i) => String.fromCharCode(65 + i));
  const polygon = input.polygon.map(([x, y], i) => plane.add(x, y, labels[i]));
  plane.path('polygon', positions(plane, polygon), true, 'active');
  sutherlandHodgman(plane, t, labels, polygon, window);
}
