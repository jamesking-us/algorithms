// Elementary cellular automata: a row of cells, each next state looked up from its three-cell neighbourhood.
//
// A neighbourhood of three cells, each 0 or 1, is one of eight patterns, 111 down to 000. The rule
// number, written in binary, lists the new state for each pattern: bit k is the new state for the
// pattern whose value is k. Every generation is one row, and the rows fill the grid downwards.
import { Prng, type GridSpec, type TracedGrid, type Tracer } from '#algoviz';

const PATTERNS = ['111', '110', '101', '100', '011', '010', '001', '000'];

/** The rule written out as a table: under each pattern, the state it produces. */
function ruleTable(t: Tracer, rule: number): TracedGrid {
  const table = t.table('rule', [`rule ${rule}`], PATTERNS);
  for (let k = 0; k < 8; k++) {
    table.set(0, k, (rule >> (7 - k)) & 1);
  }
  return table;
}

/** A live cell holds 1 and is coloured; a dead cell is left empty. */
function showLive(world: TracedGrid, r: number, c: number): void {
  world.set(r, c, 1);
  world.mark(r, c, 'done');
}

/** The state of cell c of the previous row, which is row r - 1 of the grid. Off the ends: 0, or wrap around. */
function cellAbove(world: TracedGrid, row: number[], r: number, c: number, wrap: boolean): number {
  const cols = row.length;
  if (wrap) {
    c = (c + cols) % cols;
  } else if (c < 0 || c >= cols) {
    return 0;
  }
  world.get(r - 1, c);
  return row[c];
}

/** Compute row r of the grid from row r - 1, which is `row`. */
function nextRow(world: TracedGrid, table: TracedGrid, row: number[], r: number, wrap: boolean): number[] {
  const fresh: number[] = new Array<number>(row.length).fill(0);
  for (let c = 0; c < row.length; c++) {
    const left = cellAbove(world, row, r, c - 1, wrap);
    const centre = cellAbove(world, row, r, c, wrap);
    const right = cellAbove(world, row, r, c + 1, wrap);
    const pattern = 4 * left + 2 * centre + right;
    fresh[c] = table.get(0, 7 - pattern);
    if (fresh[c] === 1) {
      showLive(world, r, c);
    }
  }
  return fresh;
}

/** Fill the grid row by row. Rows after the first `detailedRows` are computed without showing each lookup. */
function automaton(
  world: TracedGrid,
  table: TracedGrid,
  t: Tracer,
  first: number[],
  wrap: boolean,
  detailedRows: number,
): number[][] {
  const rows = [first];
  for (let c = 0; c < first.length; c++) {
    if (first[c] === 1) {
      showLive(world, 0, c);
    }
  }
  for (let r = 1; r < world.rows(); r++) {
    const detailed = r <= detailedRows;
    if (r === detailedRows + 1) {
      t.note('Skipping ahead: each further row is worked out the same way, and only its result is shown.');
    }
    if (!detailed) {
      t.pause();
    }
    rows.push(nextRow(world, table, rows[rows.length - 1], r, wrap));
    if (!detailed) {
      t.resume();
      for (let c = 0; c < first.length; c++) {
        if (rows[r][c] === 1) {
          showLive(world, r, c);
        }
      }
    }
    t.set('generation', r);
  }
  return rows;
}

interface Input {
  world: GridSpec;
  rule: number;
  wrap: boolean;
  detailed_rows: number;
  seed?: number;
  percent?: number;
}

/** The live cells drawn as O in the input's first row or, given a seed, each cell live with the given chance. */
function firstRow(input: Input, cols: number): number[] {
  if (input.seed !== undefined) {
    const prng = new Prng(input.seed);
    const percent = input.percent!;
    return Array.from({ length: cols }, () => (prng.nextInt(100) < percent ? 1 : 0));
  }
  return [...input.world.cells![0]].map((ch) => (ch === 'O' ? 1 : 0));
}

export function run(input: Input, t: Tracer): void {
  const world = t.grid('world', input.world);
  const table = ruleTable(t, input.rule);
  automaton(world, table, t, firstRow(input, world.cols()), input.wrap, input.detailed_rows);
}
