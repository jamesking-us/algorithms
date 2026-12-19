// Bresenham's line: the pixels nearest a straight line, found with integer additions only.
//
// Step one pixel at a time along the axis the line covers more of. An integer error term tracks
// how far the true line has drifted from the pixel being drawn; once the drift passes half a
// pixel, take one step along the other axis too. Everything is doubled so the half is an integer.
import type { TracedGrid, Tracer } from '#algoviz';

/** Light pixel (x, y) and write the error term into it. y grows upward, so row 0 is the top. */
function light(pixels: TracedGrid, lit: Set<string>, x: number, y: number, error: number): void {
  const r = pixels.rows() - 1 - y;
  pixels.set(r, x, error);
  pixels.mark(r, x, lit.has(`${x},${y}`) ? 'path' : 'done');
  lit.add(`${x},${y}`);
}

/** Light the pixels of the line from (x0, y0) to (x1, y1), in any of the eight octants. Returns them in order. */
function bresenham(
  pixels: TracedGrid, t: Tracer, lit: Set<string>, x0: number, y0: number, x1: number, y1: number,
): [number, number][] {
  const dx = Math.abs(x1 - x0);
  const dy = Math.abs(y1 - y0);
  const sx = x1 >= x0 ? 1 : -1;
  const sy = y1 >= y0 ? 1 : -1;
  // The octant comes down to three choices: which axis is longer, and which way each one runs.
  const steep = dy > dx;
  const [major, minor] = steep ? [dy, dx] : [dx, dy];
  t.set('major axis', steep ? 'y' : 'x');
  t.set('step', `(${sx}, ${sy})`);
  let error = 2 * minor - major; // twice the drift past the half-pixel mark, measured in units of 1 / major
  let x = x0;
  let y = y0;
  const line: [number, number][] = [];
  for (let step = 0; step <= major; step++) {
    t.set('error', error);
    light(pixels, lit, x, y, error);
    line.push([x, y]);
    if (error > 0) { // the line has drifted more than half a pixel: step along the minor axis as well
      if (steep) {
        x += sx;
      } else {
        y += sy;
      }
      error -= 2 * major;
    }
    error += 2 * minor;
    if (steep) {
      y += sy;
    } else {
      x += sx;
    }
  }
  return line;
}

interface Input {
  width: number;
  height: number;
  lines: [number, number, number, number][];
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Lit');
  t.legend('path', 'Lit again');
  t.legend('target', 'End point');
  const width = input.width;
  const height = input.height;
  const rows: string[] = [];
  for (let y = height - 1; y >= 0; y--) {
    rows.push(String(y));
  }
  const columns: string[] = [];
  for (let x = 0; x < width; x++) {
    columns.push(String(x));
  }
  const pixels = t.table('pixels', rows, columns);
  const lit = new Set<string>(); // the pixels lit so far, as "x,y"
  for (const [x0, y0, x1, y1] of input.lines) {
    t.note(`Draw a line from (${x0}, ${y0}) to (${x1}, ${y1})`);
    pixels.mark(height - 1 - y1, x1, 'target');
    bresenham(pixels, t, lit, x0, y0, x1, y1);
  }
}
