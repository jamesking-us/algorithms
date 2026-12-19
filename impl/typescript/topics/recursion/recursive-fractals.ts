// Recursive fractals: shapes drawn by replacing each piece with smaller copies of the whole, down to a set depth.
//
// The Koch curve replaces a segment with four segments a third as long, the middle two bent out at
// 60 degrees. The Sierpinski triangle replaces a triangle with the three corner triangles of half the
// size. The H-tree draws an H and then a half-size H on each of its four tips.
import { fmath, type PlaneSpec, type TracedPlane, type Tracer } from '#algoviz';

const THIRD_TURN = fmath.PI / 3; // 60 degrees

type Point = [number, number];

/** Draws one fractal on a plane; `t.enter` shows the depth of each call. */
class Fractals {
  private readonly plane: TracedPlane;
  private readonly t: Tracer;
  pieces = 0; // the smallest pieces drawn so far

  constructor(plane: TracedPlane, t: Tracer) {
    this.plane = plane;
    this.t = t;
  }

  /** Draw a Koch curve from (x, y) heading at `angle`; return where it ends. */
  koch(x: number, y: number, angle: number, length: number, depth: number): Point {
    this.t.enter('koch', { depth });
    if (depth === 0) {
      // A plain segment: walk `length` in the direction of `angle`.
      const endX = x + length * fmath.cos(angle);
      const endY = y + length * fmath.sin(angle);
      this.plane.extend('curve', endX, endY);
      this.pieces += 1;
      this.t.set('segments', this.pieces);
      this.t.exit();
      return [endX, endY];
    }
    const part = length / 3;
    // Straight, turn left 60, turn right 120, turn left 60: four copies a third the size.
    [x, y] = this.koch(x, y, angle, part, depth - 1);
    [x, y] = this.koch(x, y, angle + THIRD_TURN, part, depth - 1);
    [x, y] = this.koch(x, y, angle - THIRD_TURN, part, depth - 1);
    [x, y] = this.koch(x, y, angle, part, depth - 1);
    this.t.exit();
    return [x, y];
  }

  /** Draw the Sierpinski triangle inside the triangle with these three corners. */
  sierpinski(corners: Point[], depth: number): void {
    this.t.enter('sierpinski', { depth });
    if (depth === 0) {
      this.pieces += 1;
      this.plane.path(`triangle ${this.pieces}`, corners, true, 'path');
      this.t.set('triangles', this.pieces);
      this.t.exit();
      return;
    }
    this.plane.path('splitting', corners, true, 'active');
    const [[ax, ay], [bx, by], [cx, cy]] = corners;
    const ab: Point = [(ax + bx) / 2, (ay + by) / 2];
    const bc: Point = [(bx + cx) / 2, (by + cy) / 2];
    const ca: Point = [(cx + ax) / 2, (cy + ay) / 2];
    // Keep the three corner triangles; the middle one, upside down, is left empty.
    this.sierpinski([[ax, ay], ab, ca], depth - 1);
    this.sierpinski([ab, [bx, by], bc], depth - 1);
    this.sierpinski([ca, bc, [cx, cy]], depth - 1);
    this.t.exit();
  }

  /** Draw an H centred on (x, y), `size` wide and tall, then a smaller H-tree on each of its four tips. */
  hTree(x: number, y: number, size: number, depth: number): void {
    this.t.enter('h_tree', { depth });
    const half = size / 2;
    const west = x - half;
    const east = x + half;
    const north = y + half;
    const south = y - half;
    this.pieces += 1;
    // One stroke: down the left bar, across the middle, up the right bar.
    this.plane.path(
      `H ${this.pieces}`,
      [[west, north], [west, south], [west, y], [east, y], [east, north], [east, south]],
      false,
      depth === 0 ? 'path' : 'tree',
    );
    this.t.set('H shapes', this.pieces);
    if (depth > 0) {
      const tips: Point[] = [[west, north], [west, south], [east, north], [east, south]];
      for (const [tipX, tipY] of tips) {
        this.hTree(tipX, tipY, half, depth - 1);
      }
    }
    this.t.exit();
  }
}

/** Draw the named fractal at this depth, centred on the plane, and return how many smallest pieces it has. */
export function drawFractal(plane: TracedPlane, t: Tracer, shape: string, depth: number): number {
  const fractals = new Fractals(plane, t);
  const width = plane.xMax() - plane.xMin();
  const middleX = plane.xMin() + width / 2;
  const middleY = plane.yMin() + (plane.yMax() - plane.yMin()) / 2;
  const rise = fmath.sin(THIRD_TURN); // the height of an equilateral triangle with sides of 1
  if (shape === 'koch') {
    const size = (width * 8) / 10;
    const x = middleX - size / 2;
    const y = middleY - (size * rise) / 6; // the bump in the middle stands size * rise / 3 high
    plane.extend('curve', x, y);
    fractals.koch(x, y, 0.0, size, depth);
  } else if (shape === 'snowflake') {
    // Three Koch curves round a triangle that points down, taken clockwise so that every bump points out.
    const size = (width * 7) / 10;
    let x = middleX - size / 2;
    let y = middleY + (size * rise) / 3;
    plane.extend('curve', x, y);
    [x, y] = fractals.koch(x, y, 0.0, size, depth);
    [x, y] = fractals.koch(x, y, -2 * THIRD_TURN, size, depth);
    fractals.koch(x, y, 2 * THIRD_TURN, size, depth);
  } else if (shape === 'sierpinski') {
    const size = (width * 8) / 10;
    const left = middleX - size / 2;
    const bottom = middleY - (size * rise) / 2;
    fractals.sierpinski([[left, bottom], [left + size, bottom], [middleX, bottom + size * rise]], depth);
    plane.path('splitting', []);
  } else {
    fractals.hTree(middleX, middleY, (width * 45) / 100, depth);
  }
  return fractals.pieces;
}

export function run(input: { plane: PlaneSpec; shape: string; depth: number }, t: Tracer): void {
  const plane = t.plane('plane', input.plane);
  drawFractal(plane, t, input.shape, input.depth);
}
