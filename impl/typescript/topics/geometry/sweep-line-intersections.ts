// Bentley-Ottmann: every crossing among line segments, found by sweeping a vertical line from left to right.
//
// Everything is exact. Endpoints are whole numbers, and a crossing's x is kept as a fraction
// num / den, so events are ordered by cross-multiplying integers. Floating point is used only
// to tell the plane where to draw.
import type { PlaneSpec, TracedPlane, Tracer } from '#algoviz';

const LEFT = 0;
const CROSSING = 1;
const RIGHT = 2;

/** Segment names: A, B, ..., Z, then A1, B1, ... */
function name(i: number): string {
  const letter = String.fromCharCode(65 + (i % 26));
  return i < 26 ? letter : letter + String(Math.floor(i / 26));
}

/** Positive when a -> b -> c turns left, negative when it turns right. */
function orient(ax: number, ay: number, bx: number, by: number, cx: number, cy: number): number {
  return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
}

/** Something happens where the sweep line reaches x = num / den (den > 0). */
class Event {
  num: number;
  den: number;
  kind: number;
  a: number; // the segment; for a crossing, the one that is lower just before it
  b: number; // for a crossing, the one that is higher just before it
  point: number; // the point in the plane that marks it

  constructor(num: number, den: number, kind: number, a: number, b: number, point: number) {
    this.num = num;
    this.den = den;
    this.kind = kind;
    this.a = a;
    this.b = b;
    this.point = point;
  }
}

/**
 * Segments in general position: none vertical, no shared endpoints, no endpoint on another
 * segment, no three through one point, and no two events at the same x.
 */
class Sweep {
  t: Tracer;
  plane: TracedPlane;
  seg: number[][]; // x1, y1, x2, y2 with x1 < x2
  status: number[] = []; // the segments the sweep line cuts, from bottom to top
  events: Event[] = []; // in increasing x: the sweep takes the first
  known: boolean[][]; // crossings already scheduled
  tested = 0;
  crossings: [number, number][] = [];

  constructor(t: Tracer, plane: TracedPlane, segments: number[][]) {
    this.t = t;
    this.plane = plane;
    this.seg = segments;
    this.known = segments.map(() => new Array<boolean>(segments.length).fill(false));
  }

  // -- exact comparisons ---------------------------------------------------------

  /** Is segment s below segment u where the sweep line is, at x = num / den? */
  lower(s: number, u: number, num: number, den: number): boolean {
    // On segment s, y = y1 + (x - x1) * dy / dx = (y1 * dx * den + (num - x1 * den) * dy) / (dx * den).
    let [x1, y1, x2, y2] = this.seg[s];
    const sNum = y1 * (x2 - x1) * den + (num - x1 * den) * (y2 - y1);
    const sDen = (x2 - x1) * den;
    [x1, y1, x2, y2] = this.seg[u];
    const uNum = y1 * (x2 - x1) * den + (num - x1 * den) * (y2 - y1);
    const uDen = (x2 - x1) * den;
    return sNum * uDen < uNum * sDen;
  }

  /** Put an event into the queue, keeping it ordered by x. */
  schedule(event: Event): void {
    let i = this.events.length;
    while (i > 0 && event.num * this.events[i - 1].den < this.events[i - 1].num * event.den) {
      i--;
    }
    this.events.splice(i, 0, event);
  }

  // -- the sweep -----------------------------------------------------------------

  run(leftPoints: number[], rightPoints: number[]): [number, number][] {
    for (let s = 0; s < this.seg.length; s++) {
      this.schedule(new Event(this.seg[s][0], 1, LEFT, s, -1, leftPoints[s]));
      this.schedule(new Event(this.seg[s][2], 1, RIGHT, s, -1, rightPoints[s]));
    }
    while (this.events.length > 0) {
      const event = this.events.shift()!;
      this.plane.path('sweep', [[event.num / event.den, this.plane.yMin()],
        [event.num / event.den, this.plane.yMax()]], false, 'pivot');
      if (event.kind === LEFT) {
        this.arrive(event);
      } else if (event.kind === RIGHT) {
        this.leave(event);
      } else {
        this.cross(event);
      }
    }
    this.plane.path('sweep', []);
    return this.crossings;
  }

  /** A segment starts: put it in its place in the status and test it against its two new neighbours. */
  arrive(event: Event): void {
    const s = event.a;
    this.plane.mark(event.point, 'visited');
    let i = 0;
    while (i < this.status.length && this.lower(this.status[i], s, event.num, event.den)) {
      i++;
    }
    this.status.splice(i, 0, s);
    this.draw(s, 'active');
    this.showStatus();
    if (i > 0) {
      this.test(this.status[i - 1], s, event);
    }
    if (i + 1 < this.status.length) {
      this.test(s, this.status[i + 1], event);
    }
  }

  /** A segment ends: its two neighbours become neighbours of each other, so test them. */
  leave(event: Event): void {
    const s = event.a;
    this.plane.mark(event.point, 'visited');
    const i = this.status.indexOf(s);
    this.status.splice(i, 1);
    this.draw(s, 'done');
    this.showStatus();
    if (i > 0 && i < this.status.length) {
      this.test(this.status[i - 1], this.status[i], event);
    }
  }

  /** Two neighbours cross: report it, swap them, and test each against its new neighbour. */
  cross(event: Event): void {
    const a = event.a;
    const b = event.b;
    this.plane.mark(event.point, 'path');
    this.crossings.push([a, b]);
    this.t.set('crossings', this.crossings.length);
    const i = this.status.indexOf(a);
    this.status[i] = b;
    this.status[i + 1] = a;
    this.showStatus();
    if (i > 0) {
      this.test(this.status[i - 1], b, event);
    }
    if (i + 2 < this.status.length) {
      this.test(a, this.status[i + 2], event);
    }
  }

  /** Segments s (below) and u (above) have just become neighbours. Do they cross ahead of the sweep? */
  test(s: number, u: number, now: Event): void {
    this.tested++;
    this.t.set('pairs tested', this.tested);
    this.draw(s, 'frontier');
    this.draw(u, 'frontier');
    const [ax, ay, bx, by] = this.seg[s];
    const [cx, cy, dx, dy] = this.seg[u];
    // They cross when each segment's ends lie on opposite sides of the other one.
    const crossing = (orient(ax, ay, bx, by, cx, cy) > 0) !== (orient(ax, ay, bx, by, dx, dy) > 0) &&
      (orient(cx, cy, dx, dy, ax, ay) > 0) !== (orient(cx, cy, dx, dy, bx, by) > 0);
    if (crossing && !this.known[s][u]) {
      // The crossing is at (ax, ay) + t (bx - ax, by - ay) with t = cross(c - a, d - c) / cross(b - a, d - c).
      let den = (bx - ax) * (dy - cy) - (by - ay) * (dx - cx);
      const tNum = (cx - ax) * (dy - cy) - (cy - ay) * (dx - cx);
      let xNum = ax * den + (bx - ax) * tNum;
      let yNum = ay * den + (by - ay) * tNum;
      if (den < 0) {
        [den, xNum, yNum] = [-den, -xNum, -yNum];
      }
      // Only a crossing to the right of the sweep line is news: those to the left are done.
      if (xNum * now.den > now.num * den) {
        this.known[s][u] = this.known[u][s] = true;
        const point = this.plane.add(xNum / den, yNum / den, null, 'diamond');
        this.plane.mark(point, 'frontier');
        this.schedule(new Event(xNum, den, CROSSING, s, u, point));
      }
    }
    this.draw(s, 'active');
    this.draw(u, 'active');
  }

  // -- drawing -------------------------------------------------------------------

  draw(s: number, state: string | null): void {
    const [x1, y1, x2, y2] = this.seg[s];
    this.plane.path(name(s), [[x1, y1], [x2, y2]], false, state);
  }

  showStatus(): void {
    this.t.set('status', this.status.length > 0 ? this.status.map((s) => name(s)).join(', ') : 'empty');
  }
}

interface Input {
  plane: PlaneSpec;
  segments: [number, number, number, number][];
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('plane', input.plane);
  const segments: number[][] = [];
  for (const [x1, y1, x2, y2] of input.segments) {
    segments.push(x1 < x2 ? [x1, y1, x2, y2] : [x2, y2, x1, y1]);
  }
  const leftPoints: number[] = [];
  const rightPoints: number[] = [];
  segments.forEach(([x1, y1, x2, y2], s) => {
    leftPoints.push(plane.add(x1, y1, name(s)));
    rightPoints.push(plane.add(x2, y2));
  });
  const sweep = new Sweep(t, plane, segments);
  for (let s = 0; s < segments.length; s++) {
    sweep.draw(s, null);
  }
  t.set('brute force', Math.floor(segments.length * (segments.length - 1) / 2));
  t.set('pairs tested', 0);
  t.set('crossings', 0);
  sweep.run(leftPoints, rightPoints);
}
