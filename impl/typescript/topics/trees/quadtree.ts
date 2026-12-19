// A point-region (bucket) quadtree: squares that split into four when they hold too many points, and a range search that skips squares.
import type { TracedPlane, Tracer } from '#algoviz';

type Box = [number, number, number, number];

/** Point names: A, B, ..., Z, then A1, B1, ... */
function name(i: number): string {
  const letter = String.fromCharCode('A'.charCodeAt(0) + (i % 26));
  return i < 26 ? letter : letter + String(Math.floor(i / 26));
}

/**
 * A square of the plane: x <= px < x + size and y <= py < y + size.
 *
 * A leaf holds up to `capacity` points. A square that has split holds none itself: its
 * four children, south-west, south-east, north-west and north-east, cover it exactly.
 */
class Square {
  readonly number: number;
  readonly x: number;
  readonly y: number;
  readonly size: number;
  readonly depth: number;
  points: number[] = [];
  readonly children: Square[] = [];

  constructor(number: number, x: number, y: number, size: number, depth: number) {
    this.number = number;
    this.x = x;
    this.y = y;
    this.size = size;
    this.depth = depth;
  }

  corners(): [number, number][] {
    return [[this.x, this.y], [this.x + this.size, this.y],
      [this.x + this.size, this.y + this.size], [this.x, this.y + this.size]];
  }
}

export class Quadtree {
  private readonly t: Tracer;
  private readonly plane: TracedPlane;
  private readonly xs: number[];
  private readonly ys: number[];
  private readonly capacity: number;
  private readonly squares: Square[] = [];
  private deepest = 0;
  private readonly root: Square;
  private looked = 0;

  constructor(t: Tracer, plane: TracedPlane, xs: number[], ys: number[], size: number, capacity: number) {
    this.t = t;
    this.plane = plane;
    this.xs = xs;
    this.ys = ys;
    this.capacity = capacity;
    this.root = this.newSquare(0, 0, size, 0);
  }

  newSquare(x: number, y: number, size: number, depth: number): Square {
    const square = new Square(this.squares.length, x, y, size, depth);
    this.squares.push(square);
    this.draw(square, null);
    return square;
  }

  draw(square: Square, state: string | null): void {
    this.plane.path(`square ${square.number}`, square.corners(), true, state);
  }

  /** Which child holds the point: 0 south-west, 1 south-east, 2 north-west, 3 north-east. */
  quadrant(square: Square, p: number): number {
    const half = Math.floor(square.size / 2);
    const east = this.xs[p] >= square.x + half ? 1 : 0;
    const north = this.ys[p] >= square.y + half ? 2 : 0;
    return east + north;
  }

  // -- inserting -----------------------------------------------------------------

  /** Walk down to the leaf whose square holds the point; split it while it is full. */
  insert(p: number): void {
    let square = this.root;
    while (square.children.length > 0) {
      square = square.children[this.quadrant(square, p)];
    }
    this.draw(square, 'active');
    while (square.points.length === this.capacity) {
      this.split(square);
      this.draw(square, null);
      square = square.children[this.quadrant(square, p)];
      this.draw(square, 'active');
    }
    square.points.push(p);
    this.plane.mark(p, 'done');
    this.draw(square, null);
  }

  /** Give a full square four children and hand its points down to them. */
  split(square: Square): void {
    const half = Math.floor(square.size / 2);
    this.t.note(`The square at (${square.x}, ${square.y}) is full: split it into four of side ${half}`);
    for (let k = 0; k < 4; k++) {
      const x = square.x + half * (k % 2);
      const y = square.y + half * Math.floor(k / 2);
      square.children.push(this.newSquare(x, y, half, square.depth + 1));
    }
    for (const q of square.points) {
      square.children[this.quadrant(square, q)].points.push(q);
    }
    square.points = [];
    this.deepest = Math.max(this.deepest, square.depth + 1);
    this.t.set('squares', this.squares.length);
    this.t.set('depth', this.deepest);
  }

  // -- range search --------------------------------------------------------------

  /** Every point inside the rectangle x_lo, y_lo, x_hi, y_hi, edges included. */
  search(box: Box): number[] {
    const found: number[] = [];
    this.looked = 0;
    this.searchIn(this.root, box, found);
    return found;
  }

  private searchIn(square: Square, box: Box, found: number[]): void {
    const [xLo, yLo, xHi, yHi] = box;
    const overlaps = square.x <= xHi && xLo < square.x + square.size
      && square.y <= yHi && yLo < square.y + square.size;
    if (!overlaps) {
      // Nothing in this square can be in the rectangle: skip it and everything under it.
      this.draw(square, 'rejected');
      const skipped: number[] = [];
      this.collect(square, skipped);
      if (skipped.length > 0) {
        this.plane.markAll(skipped, 'rejected');
      }
      return;
    }
    this.draw(square, 'active');
    for (const p of square.points) {
      this.looked += 1;
      this.t.set('points tested', this.looked);
      if (xLo <= this.xs[p] && this.xs[p] <= xHi && yLo <= this.ys[p] && this.ys[p] <= yHi) {
        found.push(p);
        this.plane.mark(p, 'path');
        this.t.set('found', found.length);
      } else {
        this.plane.mark(p, 'visited');
      }
    }
    for (const child of square.children) {
      this.searchIn(child, box, found);
    }
  }

  /** The points in a square, untraced. */
  collect(square: Square, out: number[]): void {
    out.push(...square.points);
    for (const child of square.children) {
      this.collect(child, out);
    }
  }
}

interface Input {
  size: number;
  capacity: number;
  points: [number, number][];
  range?: Box;
}

export function run(input: Input, t: Tracer): void {
  const size = input.size;
  const plane = t.plane('plane', { x_min: 0, x_max: size, y_min: 0, y_max: size });
  const xs = input.points.map((p) => p[0]);
  const ys = input.points.map((p) => p[1]);
  t.set('capacity', input.capacity);
  const tree = new Quadtree(t, plane, xs, ys, size, input.capacity);
  for (let i = 0; i < xs.length; i++) {
    const p = plane.add(xs[i], ys[i], name(i));
    tree.insert(p);
  }
  if (input.range !== undefined) {
    const box: Box = [input.range[0], input.range[1], input.range[2], input.range[3]];
    plane.markAll(xs.map((_, i) => i), 'idle');
    plane.path('range', [[box[0], box[1]], [box[2], box[1]], [box[2], box[3]], [box[0], box[3]]], true, 'target');
    tree.search(box);
  }
}
