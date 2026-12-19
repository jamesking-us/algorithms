// Midpoint circle: the pixels of a circle from one eighth of it, with integer arithmetic only.
//
// Start at the rightmost point and climb, one row per step, until the circle turns 45 degrees.
// In that eighth the circle moves left at most one column per row, so each step asks one
// question: is the point halfway between the two candidate columns inside the circle? An integer
// decision variable answers it, updated by additions alone. The circle's symmetry gives the other
// seven eighths for free.
import type { TracedGrid, Tracer } from '#algoviz';

/** Light pixel (x, y) if it is on the screen. y grows upward, so row 0 is the top. */
function light(pixels: TracedGrid, x: number, y: number, state: string): void {
  if (x >= 0 && x < pixels.cols() && y >= 0 && y < pixels.rows()) {
    pixels.mark(pixels.rows() - 1 - y, x, state);
  }
}

/** Light the circle of the given radius around (cx, cy). Returns the offsets computed in the first eighth. */
function midpointCircle(pixels: TracedGrid, t: Tracer, cx: number, cy: number, radius: number): [number, number][] {
  let x = radius;
  let y = 0;
  // d = x(x - 1) + (y + 1)^2 - r^2, kept up to date by additions. It is negative exactly when the
  // point halfway between columns x - 1 and x, one row up, is inside the circle.
  let d = 1 - radius;
  const eighth: [number, number][] = [];
  while (x >= y) {
    t.set('d', d);
    // The seven mirror images: swap x and y, change their signs.
    for (const [mx, my] of [[y, x], [-y, x], [-x, y], [-x, -y], [-y, -x], [y, -x], [x, -y]]) {
      light(pixels, cx + mx, cy + my, 'done');
    }
    // The pixel the arithmetic chose, last, so that its colour wins where mirror images coincide.
    if (cx + x >= 0 && cx + x < pixels.cols() && cy + y >= 0 && cy + y < pixels.rows()) {
      pixels.set(pixels.rows() - 1 - (cy + y), cx + x, d);
    }
    light(pixels, cx + x, cy + y, 'path');
    eighth.push([x, y]);
    y++;
    if (d < 0) { // the midpoint is inside the circle: stay in this column
      d += 2 * y + 1;
    } else { // the midpoint is outside: move one column in
      x--;
      d += 2 * (y - x) + 1;
    }
  }
  return eighth;
}

interface Input {
  size: number;
  circles: [number, number, number][];
}

export function run(input: Input, t: Tracer): void {
  t.legend('path', 'Computed');
  t.legend('done', 'Mirrored');
  const size = input.size;
  const rows: string[] = [];
  for (let y = size - 1; y >= 0; y--) {
    rows.push(String(y));
  }
  const columns: string[] = [];
  for (let x = 0; x < size; x++) {
    columns.push(String(x));
  }
  const pixels = t.table('pixels', rows, columns);
  for (const [cx, cy, radius] of input.circles) {
    t.note(`Draw a circle of radius ${radius} around (${cx}, ${cy})`);
    midpointCircle(pixels, t, cx, cy, radius);
  }
}
