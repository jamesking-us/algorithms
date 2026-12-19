// Cohen-Sutherland line clipping: cut a segment down to the part inside a rectangle.
//
// Each end gets a four-bit outcode saying which of the rectangle's four lines it lies beyond.
// Two zero codes mean the whole segment is inside; a bit the two codes share means both ends are
// beyond the same line, so the whole segment is outside. Otherwise move one outside end to where
// the segment crosses one of the lines it is beyond, and look at the codes again.
import type { PlaneSpec, TracedGrid, TracedPlane, Tracer } from '#algoviz';

const TOP = 8;
const BOTTOM = 4;
const RIGHT = 2;
const LEFT = 1;
const EDGES: [number, string][] = [[TOP, 'top'], [BOTTOM, 'bottom'], [RIGHT, 'right'], [LEFT, 'left']];

/** Which of the window's four lines the point (x, y) is beyond. A point on a line is not beyond it. */
function outcode(window: number[], x: number, y: number): number {
  const [xMin, yMin, xMax, yMax] = window;
  let code = 0;
  if (y > yMax) {
    code |= TOP;
  } else if (y < yMin) {
    code |= BOTTOM;
  }
  if (x > xMax) {
    code |= RIGHT;
  } else if (x < xMin) {
    code |= LEFT;
  }
  return code;
}

/** Write an outcode into its row of the table, one bit per column. */
function showCode(codes: TracedGrid, row: number, code: number): void {
  EDGES.forEach(([bit], c) => {
    codes.set(row, c, (code & bit) !== 0 ? 1 : 0);
  });
}

/** Clip segment k, between points p and q. Returns the part inside the window, or null if there is none. */
function clip(
  plane: TracedPlane, codes: TracedGrid, t: Tracer, window: number[], p: number, q: number, k: number,
): [number, number, number, number] | null {
  const [xMin, yMin, xMax, yMax] = window;
  let x0 = plane.x(p);
  let y0 = plane.y(p);
  let x1 = plane.x(q);
  let y1 = plane.y(q);
  const startX0 = x0;
  const startY0 = y0;
  const startX1 = x1;
  const startY1 = y1;
  let code0 = outcode(window, x0, y0);
  showCode(codes, 0, code0);
  let code1 = outcode(window, x1, y1);
  showCode(codes, 1, code1);
  while (true) {
    if ((code0 | code1) === 0) {
      t.note('Both outcodes are 0000: the whole segment is inside. Keep it.');
      plane.path(`segment ${k}`, [[x0, y0], [x1, y1]], false, 'done');
      plane.markAll([p, q], 'done');
      return [x0, y0, x1, y1];
    }
    if ((code0 & code1) !== 0) {
      t.note('The outcodes share a bit: both ends are beyond the same line. Nothing is inside.');
      plane.path(`segment ${k}`, [[x0, y0], [x1, y1]], false, 'rejected');
      plane.markAll([p, q], 'rejected');
      return null;
    }
    // At least one end is outside, and the segment may still cross the window: move that end
    // to where the segment crosses the first line its code says it is beyond.
    const row = code0 !== 0 ? 0 : 1;
    const code = code0 !== 0 ? code0 : code1;
    let column: number;
    let x: number;
    let y: number;
    let line: [number, number][];
    if ((code & TOP) !== 0) {
      [column, x, y] = [0, x0 + (x1 - x0) * (yMax - y0) / (y1 - y0), yMax];
      line = [[plane.xMin(), yMax], [plane.xMax(), yMax]];
    } else if ((code & BOTTOM) !== 0) {
      [column, x, y] = [1, x0 + (x1 - x0) * (yMin - y0) / (y1 - y0), yMin];
      line = [[plane.xMin(), yMin], [plane.xMax(), yMin]];
    } else if ((code & RIGHT) !== 0) {
      [column, x, y] = [2, xMax, y0 + (y1 - y0) * (xMax - x0) / (x1 - x0)];
      line = [[xMax, plane.yMin()], [xMax, plane.yMax()]];
    } else {
      [column, x, y] = [3, xMin, y0 + (y1 - y0) * (xMin - x0) / (x1 - x0)];
      line = [[xMin, plane.yMin()], [xMin, plane.yMax()]];
    }
    t.set('clip against', EDGES[column][1]);
    codes.mark(row, column, 'pivot');
    plane.path('clip line', line, false, 'pivot');
    // Everything from the original end to the crossing is outside: grey it out, then move the end.
    if (row === 0) {
      plane.path(`piece cut off at P${k}`, [[startX0, startY0], [x, y]], false, 'rejected');
      plane.move(p, x, y);
      x0 = x;
      y0 = y;
      code0 = outcode(window, x0, y0);
    } else {
      plane.path(`piece cut off at Q${k}`, [[startX1, startY1], [x, y]], false, 'rejected');
      plane.move(q, x, y);
      x1 = x;
      y1 = y;
      code1 = outcode(window, x1, y1);
    }
    plane.path(`segment ${k}`, [[x0, y0], [x1, y1]], false, 'active');
    plane.path('clip line', []);
    codes.mark(row, column, 'idle');
    showCode(codes, row, row === 0 ? code0 : code1);
  }
}

interface Input {
  plane: PlaneSpec;
  window: [number, number, number, number];
  segments: [number, number, number, number][];
}

export function run(input: Input, t: Tracer): void {
  t.legend('target', 'Window');
  t.legend('pivot', 'Clip line');
  t.legend('active', 'Being clipped');
  t.legend('done', 'Kept');
  t.legend('rejected', 'Cut off');
  const plane = t.plane('plane', input.plane);
  const window = [...input.window];
  const [xMin, yMin, xMax, yMax] = window;
  plane.path(
    'window',
    [[xMin, yMin], [xMax, yMin], [xMax, yMax], [xMin, yMax]],
    true,
    'target',
  );
  const codes = t.table('outcodes', ['P', 'Q'], EDGES.map(([, edge]) => edge));
  input.segments.forEach(([x0, y0, x1, y1], index) => {
    const k = index + 1;
    const p = plane.add(x0, y0, `P${k}`);
    const q = plane.add(x1, y1, `Q${k}`);
    plane.path(`segment ${k}`, [[plane.x(p), plane.y(p)], [plane.x(q), plane.y(q)]], false, 'active');
    clip(plane, codes, t, window, p, q, k);
  });
}
