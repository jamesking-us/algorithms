// Conway's Game of Life: every cell lives or dies by counting its eight neighbours, all at once.
//
// A live cell with two or three live neighbours survives; a dead cell with exactly three comes
// alive; every other cell is dead in the next generation. Each generation is computed from a copy
// of the one before, so no cell sees a neighbour that has already changed.
import { Prng, type GridSpec, type TracedGrid, type TracedPlot, type Tracer } from '#algoviz';

const OFFSETS = [
  [-1, -1],
  [-1, 0],
  [-1, 1],
  [0, -1],
  [0, 1],
  [1, -1],
  [1, 0],
  [1, 1],
];

/** How many of the eight cells around (r, c) are alive. With `wrap` the board is a torus. */
function liveNeighbours(alive: boolean[][], r: number, c: number, wrap: boolean): number {
  const rows = alive.length;
  const cols = alive[0].length;
  let count = 0;
  for (const [dr, dc] of OFFSETS) {
    let nr = r + dr;
    let nc = c + dc;
    if (wrap) {
      nr = (nr + rows) % rows;
      nc = (nc + cols) % cols;
    } else if (!(0 <= nr && nr < rows && 0 <= nc && nc < cols)) {
      continue; // off the edge of a bounded board: always dead
    }
    if (alive[nr][nc]) {
      count += 1;
    }
  }
  return count;
}

/** One generation. Returns the new board; `alive` is the old one and is only read. */
function step(board: TracedGrid, alive: boolean[][], wrap: boolean): boolean[][] {
  const rows = alive.length;
  const cols = alive[0].length;
  const after: boolean[][] = Array.from({ length: rows }, () => new Array<boolean>(cols).fill(false));
  for (let r = 0; r < rows; r++) {
    for (let c = 0; c < cols; c++) {
      const n = liveNeighbours(alive, r, c, wrap);
      after[r][c] = n === 3 || (alive[r][c] && n === 2);
      if (after[r][c] && !alive[r][c]) {
        board.mark(r, c, 'frontier'); // will be born
      } else if (alive[r][c] && !after[r][c]) {
        board.mark(r, c, 'rejected'); // will die
      }
    }
  }
  // Only now, with every decision taken, does the board change.
  for (let r = 0; r < rows; r++) {
    for (let c = 0; c < cols; c++) {
      if (after[r][c] && !alive[r][c]) {
        board.mark(r, c, 'done');
      } else if (alive[r][c] && !after[r][c]) {
        board.mark(r, c, 'idle');
      }
    }
  }
  return after;
}

function population(alive: boolean[][]): number {
  return alive.reduce((sum, row) => sum + row.filter((cell) => cell).length, 0);
}

function sameBoard(a: boolean[][], b: boolean[][]): boolean {
  return a.length === b.length && a.every((row, r) => row.length === b[r].length && row.every((cell, c) => cell === b[r][c]));
}

/** Run until `generations` have passed or the board stops changing. Returns the board and the generation. */
function gameOfLife(
  board: TracedGrid,
  chart: TracedPlot,
  t: Tracer,
  alive: boolean[][],
  wrap: boolean,
  generations: number,
): [boolean[][], number] {
  for (let r = 0; r < board.rows(); r++) {
    for (let c = 0; c < board.cols(); c++) {
      if (alive[r][c]) {
        board.mark(r, c, 'done');
      }
    }
  }
  let generation = 0;
  t.set('generation', generation);
  t.set('population', population(alive));
  chart.add('population', generation, population(alive));
  while (generation < generations) {
    const after = step(board, alive, wrap);
    generation += 1;
    t.set('generation', generation);
    t.set('population', population(after));
    chart.add('population', generation, population(after));
    if (sameBoard(after, alive)) {
      t.note('Nothing changed: the board has settled into a still life.');
      return [after, generation];
    }
    alive = after;
  }
  return [alive, generation];
}

interface Input {
  board: GridSpec;
  wrap: boolean;
  generations: number;
  seed?: number;
  percent?: number;
}

/** The cells drawn as O in the input, or, given a seed, a random soup in which each cell is alive with the given chance. */
function startingBoard(input: Input, rows: number, cols: number): boolean[][] {
  if (input.seed !== undefined) {
    const prng = new Prng(input.seed);
    const percent = input.percent!;
    return Array.from({ length: rows }, () => Array.from({ length: cols }, () => prng.nextInt(100) < percent));
  }
  return input.board.cells!.map((line) => [...line].map((ch) => ch === 'O'));
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Alive');
  t.legend('frontier', 'Being born');
  t.legend('rejected', 'Dying');
  const board = t.grid('board', input.board);
  const chart = t.plot('population', ['population'], 'generation', 'cells alive');
  const alive = startingBoard(input, board.rows(), board.cols());
  gameOfLife(board, chart, t, alive, input.wrap, input.generations);
}
