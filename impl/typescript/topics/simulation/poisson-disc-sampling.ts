// Poisson-disc sampling (Bridson's algorithm): random points, no two closer than r, packed until no more fit.
//
// An active list holds the points that may still have room around them. Repeatedly pick one at
// random and throw up to k candidates into the ring between r and 2r around it. A candidate is kept
// if no point lies within r of it; then it becomes active too. If all k candidates fail, the point
// is retired. A background grid of cells of side r / sqrt(2) holds at most one point per cell, so
// checking a candidate means looking at the 5 by 5 cells around it, not at every point.
import { Prng, fmath, type PlaneSpec, type TracedGrid, type TracedPlane, type Tracer } from '#algoviz';

const TAU = 6.283185307179586;
const SQRT2 = 1.4142135623730951;

/** Twenty-four points round a circle. */
function ring(x: number, y: number, radius: number): [number, number][] {
  const points: [number, number][] = [];
  for (let k = 0; k < 24; k++) {
    points.push([x + radius * fmath.cos((TAU * k) / 24), y + radius * fmath.sin((TAU * k) / 24)]);
  }
  return points;
}

class Sampler {
  plane: TracedPlane;
  background: TracedGrid;
  radius: number;
  cell: number;
  owner: number[][]; // owner[j][i]: the point in a cell

  constructor(plane: TracedPlane, background: TracedGrid, radius: number, cell: number) {
    this.plane = plane;
    this.background = background;
    this.radius = radius;
    this.cell = cell;
    this.owner = Array.from({ length: background.rows() }, () => new Array<number>(background.cols()).fill(-1));
  }

  /** The background cell (column i, row j counted from the bottom) that holds the position. */
  cellOf(x: number, y: number): [number, number] {
    return [Math.trunc((x - this.plane.xMin()) / this.cell), Math.trunc((y - this.plane.yMin()) / this.cell)];
  }

  /** A point closer than r to (x, y), or -1. Only the 5 by 5 cells around its cell can hold one. */
  conflict(x: number, y: number): number {
    const [i, j] = this.cellOf(x, y);
    for (let jj = Math.max(j - 2, 0); jj < Math.min(j + 3, this.owner.length); jj++) {
      for (let ii = Math.max(i - 2, 0); ii < Math.min(i + 3, this.owner[0].length); ii++) {
        const q = this.owner[jj][ii];
        if (q >= 0) {
          const dx = this.plane.x(q) - x;
          const dy = this.plane.y(q) - y;
          if (dx * dx + dy * dy < this.radius * this.radius) {
            return q;
          }
        }
      }
    }
    return -1;
  }

  /** Add a point, record it in its background cell and make it active. */
  keep(x: number, y: number): number {
    const p = this.plane.add(x, y);
    const [i, j] = this.cellOf(x, y);
    this.owner[j][i] = p;
    this.background.set(this.background.rows() - 1 - j, i, p); // the grid's top row is the top of the plane
    this.plane.mark(p, 'frontier');
    return p;
  }
}

/** Bridson's algorithm. Returns the points, in the order they were kept. */
function poissonDisc(plane: TracedPlane, background: TracedGrid, t: Tracer, radius: number, tries: number, prng: Prng): number[] {
  const sampler = new Sampler(plane, background, radius, radius / SQRT2);
  const width = plane.xMax() - plane.xMin();
  const height = plane.yMax() - plane.yMin();
  let x = plane.xMin() + prng.nextDouble() * width;
  let y = plane.yMin() + prng.nextDouble() * height;
  const points = [sampler.keep(x, y)];
  const active = [points[0]];
  t.set('active', active.length);
  while (active.length > 0) {
    const k = prng.nextInt(active.length);
    const p = active[k];
    plane.mark(p, 'active');
    plane.path('inner', ring(plane.x(p), plane.y(p), radius), true, 'active');
    plane.path('outer', ring(plane.x(p), plane.y(p), 2.0 * radius), true, 'active');
    let found = false;
    const thrown: number[] = []; // candidates that failed, removed together at the end of the round
    for (let attempt = 0; attempt < tries; attempt++) {
      const angle = TAU * prng.nextDouble();
      const distance = radius * (1.0 + prng.nextDouble());
      x = plane.x(p) + distance * fmath.cos(angle);
      y = plane.y(p) + distance * fmath.sin(angle);
      if (!(plane.xMin() <= x && x < plane.xMax() && plane.yMin() <= y && y < plane.yMax())) {
        continue; // outside the plane: a wasted try
      }
      const q = sampler.conflict(x, y);
      if (q < 0) {
        points.push(sampler.keep(x, y));
        active.push(points[points.length - 1]);
        found = true;
        break;
      }
      const candidate = plane.add(x, y);
      plane.pair(candidate, q); // too close to q
      thrown.push(candidate);
    }
    if (thrown.length > 0) {
      plane.removeAll(thrown);
    }
    if (found) {
      plane.mark(p, 'frontier');
    } else {
      active[k] = active[active.length - 1]; // no room around p: retire it
      active.pop();
      plane.mark(p, 'done');
    }
    t.set('active', active.length);
    t.set('points', points.length);
  }
  plane.path('inner', []);
  plane.path('outer', []);
  return points;
}

interface Input {
  plane: PlaneSpec;
  radius: number;
  tries: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'Active');
  t.legend('active', 'Throwing around this point');
  t.legend('done', 'Retired: no room left');
  const plane = t.plane('plane', input.plane);
  const radius = input.radius;
  const cell = radius / SQRT2;
  const cols = Math.trunc((plane.xMax() - plane.xMin()) / cell) + 1;
  const rows = Math.trunc((plane.yMax() - plane.yMin()) / cell) + 1;
  const background = t.grid('background', { cells: new Array<string>(rows).fill('.'.repeat(cols)) });
  t.set('r', radius);
  t.set('k', input.tries);
  poissonDisc(plane, background, t, radius, input.tries, new Prng(input.seed));
}
