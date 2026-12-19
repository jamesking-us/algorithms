// The forest-fire model of Drossel and Schwabl: trees grow, lightning strikes, and fire spreads from tree to tree.
//
// Every cell is empty, a tree or burning, and all cells change at once, each generation computed from the one
// before: a burning cell burns out and is empty; a tree catches fire if a neighbour above, right, below or left
// of it is burning, and otherwise is struck by lightning with the small chance f; an empty cell grows a tree with
// chance p. Fires sweep through whole clusters of trees, so the forest never settles: it grows dense, burns in
// large fires and grows again.
import { Prng, type TracedGrid, type TracedPlot, type Tracer } from '#algoviz';

const EMPTY = 0;
const TREE = 1;
const BURNING = 2;
const STEPS: [number, number][] = [[-1, 0], [0, 1], [1, 0], [0, -1]]; // above, right, below, left

/** Whether a neighbour of (r, c) above, right, below or left of it is burning. */
function burningNeighbour(cells: number[][], r: number, c: number): boolean {
  const rows = cells.length;
  const cols = cells[0].length;
  return STEPS.some(
    ([dr, dc]) => 0 <= r + dr && r + dr < rows && 0 <= c + dc && c + dc < cols && cells[r + dr][c + dc] === BURNING,
  );
}

/** One generation. `cells` is the old forest and is only read; returns the new one. The random draws are made
 * in reading order: one for every tree with no burning neighbour, one for every empty cell. */
function nextGeneration(forest: TracedGrid, cells: number[][], grow: number, lightning: number, prng: Prng): number[][] {
  const rows = cells.length;
  const cols = cells[0].length;
  const after = cells.map((row) => [...row]);
  for (let r = 0; r < rows; r++) {
    for (let c = 0; c < cols; c++) {
      if (cells[r][c] === BURNING) {
        after[r][c] = EMPTY;
        forest.mark(r, c, 'idle');
      } else if (cells[r][c] === TREE) {
        if (burningNeighbour(cells, r, c)) {
          after[r][c] = BURNING;
          forest.mark(r, c, 'path');
        } else if (prng.nextDouble() < lightning) {
          after[r][c] = BURNING;
          forest.mark(r, c, 'frontier');
        }
      } else if (prng.nextDouble() < grow) {
        after[r][c] = TREE;
        forest.mark(r, c, 'done');
      }
    }
  }
  return after;
}

function count(cells: number[][], state: number): number {
  let total = 0;
  for (const row of cells) {
    for (const cell of row) {
      if (cell === state) {
        total++;
      }
    }
  }
  return total;
}

/** Run for `generations` generations, or until nothing burns and nothing can grow or ignite. */
function forestFire(
  forest: TracedGrid,
  chart: TracedPlot,
  t: Tracer,
  cells: number[][],
  grow: number,
  lightning: number,
  generations: number,
  prng: Prng,
): number[][] {
  chart.add('trees', 0, count(cells, TREE));
  chart.add('burning', 0, count(cells, BURNING));
  for (let generation = 1; generation <= generations; generation++) {
    cells = nextGeneration(forest, cells, grow, lightning, prng);
    t.set('generation', generation);
    chart.add('trees', generation, count(cells, TREE));
    chart.add('burning', generation, count(cells, BURNING));
    if (count(cells, BURNING) === 0 && grow === 0 && lightning === 0) {
      t.note('Nothing is burning and nothing can grow: the fire is out.');
      break;
    }
  }
  return cells;
}

interface Input {
  rows: number;
  cols: number;
  density: number;
  fires?: [number, number][];
  grow: number;
  lightning: number;
  generations: number;
  seed: number;
}

/** Trees on `density` percent of the cells, chosen at random, with fires at the cells listed in `fires`. */
function startingForest(input: Input, prng: Prng): number[][] {
  const cells: number[][] = [];
  for (let r = 0; r < input.rows; r++) {
    const row: number[] = [];
    for (let c = 0; c < input.cols; c++) {
      row.push(prng.nextInt(100) < input.density ? TREE : EMPTY);
    }
    cells.push(row);
  }
  for (const [r, c] of input.fires ?? []) {
    cells[r][c] = BURNING;
  }
  return cells;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Tree');
  t.legend('path', 'Burning');
  t.legend('frontier', 'Struck by lightning');
  const prng = new Prng(input.seed);
  const cells = startingForest(input, prng);
  const forest = t.grid('forest', { cells: new Array<string>(input.rows).fill('.'.repeat(input.cols)) });
  for (let r = 0; r < forest.rows(); r++) {
    for (let c = 0; c < forest.cols(); c++) {
      if (cells[r][c] === TREE) {
        forest.mark(r, c, 'done');
      } else if (cells[r][c] === BURNING) {
        forest.mark(r, c, 'path');
      }
    }
  }
  const chart = t.plot('counts', ['trees', 'burning'], 'generation', 'cells');
  t.set('p (grow)', input.grow);
  t.set('f (lightning)', input.lightning);
  forestFire(forest, chart, t, cells, input.grow, input.lightning, input.generations, prng);
}
