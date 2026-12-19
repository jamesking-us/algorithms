// Xiaolin Wu's line: an anti-aliased line that lights two pixels in every column, in proportion.
//
// Step one pixel at a time along the axis the line covers more of, as Bresenham does. In each
// column the true line passes between two pixels; light both, each with the share of the line
// that is nearer to it. The fractional part of the line's height decides the split.
import type { TracedGrid, Tracer } from '#algoviz';

/**
 * Add `coverage` of ink to pixel (x, y). y grows upward, so row 0 is the top.
 *
 * Ink already there (from another line) is kept: the new ink covers the share of the pixel
 * that is still blank, so a pixel never gets brighter than 1.
 */
function plot(wu: TracedGrid, x: number, y: number, coverage: number): void {
  const r = wu.rows() - 1 - y;
  if (coverage <= 0.0 || r < 0 || r >= wu.rows() || x < 0 || x >= wu.cols()) {
    return;
  }
  const old = wu.getReal(r, x);
  const brightness = old + coverage - old * coverage;
  wu.setReal(r, x, brightness);
  wu.mark(r, x, brightness >= 0.5 ? 'done' : 'visited');
}

/** Draw the line from (x0, y0) to (x1, y1) into `wu`, and the one-pixel-per-column line into `jagged`. */
function wuLine(wu: TracedGrid, jagged: TracedGrid, t: Tracer, x0: number, y0: number, x1: number, y1: number): void {
  // Walk along the longer axis, left to right. A steep line is drawn with x and y swapped.
  const steep = Math.abs(y1 - y0) > Math.abs(x1 - x0);
  if (steep) {
    [x0, y0, x1, y1] = [y0, x0, y1, x1];
  }
  if (x0 > x1) {
    [x0, y0, x1, y1] = [x1, y1, x0, y0];
  }
  const dx = x1 - x0;
  const dy = y1 - y0;
  t.set('gradient', dx !== 0 ? dy / dx : 0.0);

  for (let x = x0; x <= x1; x++) {
    // Where the true line crosses this column. The product is a whole number, so the end lands exactly.
    const y = dx !== 0 ? y0 + (dy * (x - x0)) / dx : y0;
    const below = Math.floor(y);
    const fraction = y - below;
    t.set('y', y);
    // The pixel below gets the share the line is far from the one above, and vice versa.
    let [a, b] = steep ? [below, x] : [x, below];
    plot(wu, a, b, 1.0 - fraction);
    [a, b] = steep ? [below + 1, x] : [x, below + 1];
    plot(wu, a, b, fraction);
    // Bresenham lights only the nearer of the two pixels, at full brightness.
    const nearest = fraction > 0.5 ? below + 1 : below;
    [a, b] = steep ? [nearest, x] : [x, nearest];
    const r = jagged.rows() - 1 - b;
    jagged.set(r, a, 1);
    jagged.mark(r, a, 'done');
  }
}

interface Input {
  width: number;
  height: number;
  lines: [number, number, number, number][];
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Half covered or more');
  t.legend('visited', 'Less than half covered');
  const width = input.width;
  const height = input.height;
  const rows: string[] = [];
  for (let y = height - 1; y >= 0; y--) {
    rows.push(String(y));
  }
  const cols: string[] = [];
  for (let x = 0; x < width; x++) {
    cols.push(String(x));
  }
  const wu = t.table('anti-aliased', rows, cols);
  const jagged = t.table('one pixel per column', rows, cols);
  for (const [x0, y0, x1, y1] of input.lines) {
    t.note(`Draw a line from (${x0}, ${y0}) to (${x1}, ${y1})`);
    wuLine(wu, jagged, t, x0, y0, x1, y1);
  }
}
