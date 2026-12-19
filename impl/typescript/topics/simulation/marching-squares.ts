// Marching squares: draw the contour line where a sampled field crosses a level, one square cell at a time.
//
// The field is known only at the corners of a grid of cells. A corner is inside if its value is at or above the
// level. Each cell turns its four corners into a 4-bit case number (top left 8, top right 4, bottom right 2,
// bottom left 1), and a table of the 16 cases says which of the cell's edges the contour crosses and how to join
// them. Where it crosses an edge is found by linear interpolation between the two corner values. Cases 5 and 10,
// two inside corners facing each other diagonally, are ambiguous: the average of the four corners decides whether
// the inside corners join through the middle of the cell.
import type { TracedGrid, TracedPlane, Tracer } from '#algoviz';

const TOP = 0;
const RIGHT = 1;
const BOTTOM = 2;
const LEFT = 3;

// The pairs of edges each case joins with a line. Cases 5 and 10 are given for a middle that is outside;
// `segments` swaps them when the middle is inside.
const CASES: [number, number][][] = [
  [], [[LEFT, BOTTOM]], [[BOTTOM, RIGHT]], [[LEFT, RIGHT]],
  [[TOP, RIGHT]], [[LEFT, BOTTOM], [TOP, RIGHT]], [[TOP, BOTTOM]], [[LEFT, TOP]],
  [[LEFT, TOP]], [[TOP, BOTTOM]], [[LEFT, TOP], [BOTTOM, RIGHT]], [[TOP, RIGHT]],
  [[LEFT, RIGHT]], [[BOTTOM, RIGHT]], [[LEFT, BOTTOM]], [],
];

/** The cell's four corner bits: top left 8, top right 4, bottom right 2, bottom left 1. */
function caseNumber(values: number[][], r: number, c: number, level: number): number {
  let result = 0;
  if (values[r][c] >= level) {
    result += 8;
  }
  if (values[r][c + 1] >= level) {
    result += 4;
  }
  if (values[r + 1][c + 1] >= level) {
    result += 2;
  }
  if (values[r + 1][c] >= level) {
    result += 1;
  }
  return result;
}

/** The edge pairs to join. In the two saddle cases a middle at or above the level joins the inside corners,
 * which cuts off the two outside corners instead. */
function segments(values: number[][], r: number, c: number, kind: number, level: number): [number, number][] {
  if (kind === 5 || kind === 10) {
    const middle = values[r][c] + values[r][c + 1] + values[r + 1][c + 1] + values[r + 1][c];
    if (middle >= 4.0 * level) {
      return CASES[15 - kind];
    }
  }
  return CASES[kind];
}

/** Where the contour crosses an edge of cell (r, c), interpolated between the edge's two corners. Corner (i, j)
 * of the grid is at x = j, y = rows - i, so the picture is the right way up. */
function crossing(values: number[][], rows: number, r: number, c: number, edge: number, level: number): [number, number] {
  let r1: number;
  let c1: number;
  let r2: number;
  let c2: number;
  if (edge === TOP) {
    [r1, c1, r2, c2] = [r, c, r, c + 1];
  } else if (edge === RIGHT) {
    [r1, c1, r2, c2] = [r, c + 1, r + 1, c + 1];
  } else if (edge === BOTTOM) {
    [r1, c1, r2, c2] = [r + 1, c, r + 1, c + 1];
  } else {
    [r1, c1, r2, c2] = [r, c, r + 1, c];
  }
  const a = values[r1][c1];
  const b = values[r2][c2];
  const t = (level - a) / (b - a);
  return [c1 + t * (c2 - c1), rows - r1 + t * (rows - r2 - (rows - r1))];
}

/** Visit every cell, record its case and draw its pieces of contour. Returns the number of pieces. */
function marchingSquares(plane: TracedPlane, cases: TracedGrid, t: Tracer, values: number[][], level: number): number {
  const rows = values.length - 1;
  const cols = values[0].length - 1;
  let pieces = 0;
  for (let r = 0; r < rows; r++) {
    for (let c = 0; c < cols; c++) {
      plane.path('cell', [[c, rows - r], [c + 1, rows - r], [c + 1, rows - r - 1], [c, rows - r - 1]], true, 'active');
      const kind = caseNumber(values, r, c, level);
      cases.set(r, c, kind);
      for (const [edge1, edge2] of segments(values, r, c, kind, level)) {
        pieces++;
        plane.path(
          `piece ${pieces}`,
          [crossing(values, rows, r, c, edge1, level), crossing(values, rows, r, c, edge2, level)],
          false,
          'path',
        );
      }
    }
  }
  plane.path('cell', []);
  t.set('pieces', pieces);
  return pieces;
}

interface Input {
  values: number[][];
  level: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Inside (at or above the level)');
  t.legend('active', 'Cell being cased');
  t.legend('path', 'Contour');
  const values = input.values;
  const level = input.level;
  const rows = values.length - 1;
  const cols = values[0].length - 1;
  const plane = t.plane('field', { x_min: 0, x_max: cols, y_min: 0, y_max: rows });
  plane.setField(cols + 1, rows + 1, (x, y) => values[rows - Math.trunc(y)][Math.trunc(x)]);
  const inside: number[] = [];
  for (let i = 0; i < rows + 1; i++) {
    for (let j = 0; j < cols + 1; j++) {
      const point = plane.add(j, rows - i, String(values[i][j]));
      if (values[i][j] >= level) {
        inside.push(point);
      }
    }
  }
  plane.markAll(inside, 'done');
  const cases = t.grid('cases', { cells: new Array<string>(rows).fill('.'.repeat(cols)) });
  t.set('level', level);
  marchingSquares(plane, cases, t, values, level);
}
