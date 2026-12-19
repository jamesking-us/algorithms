// Half-plane intersection: the region on the left of every one of n directed lines, in O(n log n).
//
// Sort the lines by direction. Then go through them in that order, keeping a deque of the lines
// that still bound the region. A new line can make the corner at either end of the deque
// infeasible: pop that end, and repeat. Finally trim the ends against each other. The corners
// between neighbouring lines in the deque are the corners of the region.
import type { PlaneSpec, TracedPlane, TracedText, Tracer } from '#algoviz';

const EPS = 1e-9; // how far outside a half-plane a point must be to count as outside it

/** The points to the left of the directed line through (px, py) with direction (dx, dy). */
class HalfPlane {
  name: string;
  px: number;
  py: number;
  dx: number;
  dy: number;

  constructor(name: string, px: number, py: number, dx: number, dy: number) {
    this.name = name;
    this.px = px;
    this.py = py;
    this.dx = dx;
    this.dy = dy;
  }

  /** Is (x, y) strictly to the right of the line? */
  outside(x: number, y: number): boolean {
    return this.dx * (y - this.py) - this.dy * (x - this.px) < -EPS;
  }
}

/** Does the direction point into the upper half (angles from 0 up to, not including, 180 degrees)? */
function upper(h: HalfPlane): boolean {
  return h.dy > 0 || (h.dy === 0 && h.dx > 0);
}

/** Order by the angle of the direction, counter-clockwise from the positive x axis, without computing it. */
function byDirection(a: HalfPlane, b: HalfPlane): number {
  if (upper(a) !== upper(b)) {
    return upper(a) ? -1 : 1;
  }
  const turn = a.dx * b.dy - a.dy * b.dx;
  if (turn !== 0) {
    return turn > 0 ? -1 : 1;
  }
  return 0;
}

/** Where the two lines cross. They must not be parallel. */
function meet(a: HalfPlane, b: HalfPlane): [number, number] {
  const t = ((b.px - a.px) * b.dy - (b.py - a.py) * b.dx) / (a.dx * b.dy - a.dy * b.dx);
  return [a.px + t * a.dx, a.py + t * a.dy];
}

function parallel(a: HalfPlane, b: HalfPlane): boolean {
  return a.dx * b.dy - a.dy * b.dx === 0;
}

/** Draw the corners between neighbouring lines in the deque: the boundary of the region so far. */
function showChain(plane: TracedPlane, deque: HalfPlane[], closed: boolean): void {
  const corners: [number, number][] = [];
  for (let k = 0; k < deque.length - 1; k++) {
    corners.push(meet(deque[k], deque[k + 1]));
  }
  if (closed) {
    corners.push(meet(deque[deque.length - 1], deque[0]));
  }
  plane.path('region', corners, closed, closed ? 'done' : 'active');
}

/** Return the corners of the region inside every half-plane, counter-clockwise; empty if there is none. */
function intersect(plane: TracedPlane, text: TracedText, t: Tracer, lines: HalfPlane[]): [number, number][] {
  const order = [...lines.keys()].sort((i, j) => byDirection(lines[i], lines[j]) || i - j);
  const deque: HalfPlane[] = [];
  for (const i of order) {
    const h = lines[i];
    plane.path(h.name, lineEnds(plane, h), false, 'pivot');
    // A corner at either end of the deque that lies outside the new half-plane is cut off.
    while (deque.length >= 2 && h.outside(...meet(deque[deque.length - 1], deque[deque.length - 2]))) {
      drop(plane, deque.pop()!);
      text.remove(deque.length);
      showChain(plane, deque, false);
    }
    while (deque.length >= 2 && h.outside(...meet(deque[0], deque[1]))) {
      drop(plane, deque.shift()!);
      text.remove(0);
      showChain(plane, deque, false);
    }
    if (deque.length > 0 && parallel(h, deque[deque.length - 1])) {
      const last = deque[deque.length - 1];
      if (h.dx * last.dx + h.dy * last.dy < 0) {
        t.note(`${h.name} faces ${last.name} with nothing between them: the region is empty`);
        return finish(plane, t, []);
      }
      if (!h.outside(last.px, last.py)) {
        drop(plane, h); // the same direction, but further out: it adds nothing
        continue;
      }
      drop(plane, deque.pop()!); // the same direction, further in: it replaces the last line
      text.remove(deque.length);
    }
    deque.push(h);
    text.append(h.name);
    plane.path(h.name, lineEnds(plane, h), false, 'active');
    showChain(plane, deque, false);
  }

  // The two ends can still cut each other off.
  while (deque.length >= 3 && deque[0].outside(...meet(deque[deque.length - 1], deque[deque.length - 2]))) {
    drop(plane, deque.pop()!);
    text.remove(deque.length);
    showChain(plane, deque, false);
  }
  while (deque.length >= 3 && deque[deque.length - 1].outside(...meet(deque[0], deque[1]))) {
    drop(plane, deque.shift()!);
    text.remove(0);
    showChain(plane, deque, false);
  }
  if (deque.length < 3 || parallel(deque[deque.length - 1], deque[0])) {
    t.note('Too few lines are left to close a region: it is empty');
    return finish(plane, t, []);
  }
  const corners = deque.map((_, k) => meet(deque[k], deque[(k + 1) % deque.length]));
  if (area(corners) <= EPS) {
    // The sweep assumes the answer has some area; when the lines only touch, what is left is a sliver of nothing.
    t.note('The lines leave at most a point or a segment: no region');
    return finish(plane, t, []);
  }
  showChain(plane, deque, true);
  return finish(plane, t, corners);
}

/** The area of a polygon whose corners run counter-clockwise (the shoelace formula). */
function area(corners: [number, number][]): number {
  let twice = 0.0;
  for (let k = 0; k < corners.length; k++) {
    const [x0, y0] = corners[k];
    const [x1, y1] = corners[(k + 1) % corners.length];
    twice += x0 * y1 - x1 * y0;
  }
  return twice / 2.0;
}

/** Report the corners and the area of the region. */
function finish(plane: TracedPlane, t: Tracer, corners: [number, number][]): [number, number][] {
  if (corners.length === 0) {
    plane.path('region', []);
  }
  t.set('corners', corners.length);
  t.set('area', area(corners));
  return corners;
}

/** A line no longer bounds the region: grey it out. */
function drop(plane: TracedPlane, h: HalfPlane): void {
  plane.path(h.name, lineEnds(plane, h), false, 'rejected');
}

/** Two points far along the line either way, so that the drawing, clipped to the plane, crosses it. */
function lineEnds(plane: TracedPlane, h: HalfPlane): [number, number][] {
  const span = plane.xMax() - plane.xMin() + plane.yMax() - plane.yMin();
  const reach = span / Math.max(Math.abs(h.dx), Math.abs(h.dy));
  return [[h.px - reach * h.dx, h.py - reach * h.dy], [h.px + reach * h.dx, h.py + reach * h.dy]];
}

interface Input {
  plane: PlaneSpec;
  lines: [number, number, number, number][];
}

export function run(input: Input, t: Tracer): void {
  t.legend('pivot', 'Line being added');
  t.legend('active', 'Line in the deque');
  t.legend('rejected', 'Line dropped');
  t.legend('done', 'Region');
  const plane = t.plane('plane', input.plane);
  const lines: HalfPlane[] = [];
  input.lines.forEach(([x0, y0, x1, y1], k) => {
    const h = new HalfPlane(String.fromCharCode(65 + k), x0, y0, x1 - x0, y1 - y0);
    lines.push(h);
    plane.path(h.name, lineEnds(plane, h));
    plane.add((x0 + x1) / 2.0, (y0 + y1) / 2.0, h.name);
  });
  // The four sides of the plane, counter-clockwise, keep the region bounded.
  const xMin = plane.xMin();
  const xMax = plane.xMax();
  const yMin = plane.yMin();
  const yMax = plane.yMax();
  lines.push(new HalfPlane('s', xMin, yMin, 1.0, 0.0));
  lines.push(new HalfPlane('e', xMax, yMin, 0.0, 1.0));
  lines.push(new HalfPlane('n', xMax, yMax, -1.0, 0.0));
  lines.push(new HalfPlane('w', xMin, yMax, 0.0, -1.0));
  const text = t.text('deque', '');
  intersect(plane, text, t, lines);
}
