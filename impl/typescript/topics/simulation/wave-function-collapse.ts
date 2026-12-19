// Wave function collapse: fill a grid with tiles so that every pair of neighbours is allowed by the rules.
//
// Every cell starts with every tile possible; the grid shows how many are left. Repeatedly collapse the
// undecided cell with the fewest possibilities (ties broken at random) to one tile, chosen at random
// in proportion to the tile weights, then propagate: a neighbour keeps only the tiles that some
// remaining tile of the changed cell allows next to it, and every cell that loses a tile passes the
// change on. If a cell is left with no tile at all, that is a contradiction: start again.
import { Prng, type TracedGrid, type Tracer } from '#algoviz';

const TILE_STATES = ['tree', 'frontier', 'done', 'rejected', 'pivot', 'visited']; // the colour of each tile, in order
const STEPS: [number, number][] = [[-1, 0], [0, 1], [1, 0], [0, -1]];

/** The number of tiles in a set of options (one bit per tile). */
function count(options: number): number {
  let k = 0;
  while (options !== 0) {
    k += options & 1;
    options >>= 1;
  }
  return k;
}

/** The position of the highest set bit plus one: Python's int.bit_length(). */
function bitLength(n: number): number {
  return 32 - Math.clz32(n);
}

/** One of the options, at random in proportion to its weight. */
function choose(options: number, weights: number[], prng: Prng): number {
  let total = 0;
  for (let tile = 0; tile < weights.length; tile++) {
    if (((options >> tile) & 1) !== 0) {
      total += weights[tile];
    }
  }
  let x = prng.nextInt(total);
  for (let tile = 0; tile < weights.length; tile++) {
    const w = weights[tile];
    if (((options >> tile) & 1) !== 0) {
      if (x < w) {
        return tile;
      }
      x -= w;
    }
  }
  throw new Error('unreachable');
}

/** An undecided cell with the fewest options, at random among the ties; null when every cell is decided. */
function lowest(possible: number[][], prng: Prng): [number, number] | null {
  let best = 0;
  let ties: [number, number][] = [];
  for (let r = 0; r < possible.length; r++) {
    const row = possible[r];
    for (let c = 0; c < row.length; c++) {
      const k = count(row[c]);
      if (k > 1 && (ties.length === 0 || k < best)) {
        best = k;
        ties = [[r, c]];
      } else if (k > 1 && k === best) {
        ties.push([r, c]);
      }
    }
  }
  return ties.length > 0 ? ties[prng.nextInt(ties.length)] : null;
}

/** Write the number of options; a decided cell takes its tile's colour, an empty one the contradiction's. */
function show(world: TracedGrid, r: number, c: number, options: number): void {
  const k = count(options);
  world.set(r, c, k);
  if (k === 1) {
    world.mark(r, c, TILE_STATES[bitLength(options) - 1]);
  } else if (k === 0) {
    world.mark(r, c, 'path');
  }
}

/** Spread the change at (r, c) to its neighbours, and theirs. False on a contradiction. */
function propagate(world: TracedGrid, possible: number[][], allowed: number[], r: number, c: number): boolean {
  const stack: [number, number][] = [[r, c]];
  while (stack.length > 0) {
    [r, c] = stack.pop()!;
    let support = 0; // every tile that some remaining tile of (r, c) allows next to it
    for (let tile = 0; tile < allowed.length; tile++) {
      if (((possible[r][c] >> tile) & 1) !== 0) {
        support |= allowed[tile];
      }
    }
    for (const [dr, dc] of STEPS) {
      const rr = r + dr;
      const cc = c + dc;
      if (0 <= rr && rr < world.rows() && 0 <= cc && cc < world.cols()) {
        const narrowed = possible[rr][cc] & support;
        if (narrowed !== possible[rr][cc]) {
          possible[rr][cc] = narrowed;
          show(world, rr, cc, narrowed);
          if (narrowed === 0) {
            return false;
          }
          stack.push([rr, cc]);
        }
      }
    }
  }
  return true;
}

/** Fill the grid; start over after a contradiction. Returns the tile of every cell. */
function waveFunctionCollapse(world: TracedGrid, t: Tracer, allowed: number[], weights: number[], prng: Prng): number[][] {
  const full = (1 << weights.length) - 1;
  const possible = Array.from({ length: world.rows() }, () => new Array<number>(world.cols()).fill(full));
  let attempt = 1;
  t.set('attempt', attempt);
  while (true) {
    const cell = lowest(possible, prng);
    if (cell === null) {
      return possible.map((row) => row.map((options) => bitLength(options) - 1));
    }
    const [r, c] = cell;
    world.mark(r, c, 'active');
    possible[r][c] = 1 << choose(possible[r][c], weights, prng);
    show(world, r, c, possible[r][c]);
    if (!propagate(world, possible, allowed, r, c)) {
      t.note('Contradiction: a cell has no tile left. Wave function collapse does not backtrack: clear the grid and start again.');
      for (let rr = 0; rr < possible.length; rr++) {
        const row = possible[rr];
        for (let cc = 0; cc < row.length; cc++) {
          if (row[cc] !== full) {
            world.set(rr, cc, weights.length);
            world.mark(rr, cc, 'idle');
            row[cc] = full;
          }
        }
      }
      attempt++;
      t.set('attempt', attempt);
    }
  }
}

/** Python's str.capitalize(): the first letter upper case, the rest lower case. */
function capitalize(name: string): string {
  return name.slice(0, 1).toUpperCase() + name.slice(1).toLowerCase();
}

interface Input {
  tiles: string[];
  neighbours: [string, string][];
  weights: number[];
  rows: number;
  cols: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  const tiles = input.tiles;
  const index = new Map<string, number>(tiles.map((name, k) => [name, k]));
  const allowed = new Array<number>(tiles.length).fill(0); // allowed[a]: the tiles that may sit next to tile a, one bit each
  for (const [a, b] of input.neighbours) {
    allowed[index.get(a)!] |= 1 << index.get(b)!;
    allowed[index.get(b)!] |= 1 << index.get(a)!;
  }
  t.legend('active', 'Collapsing');
  tiles.forEach((name, k) => t.legend(TILE_STATES[k], capitalize(name)));
  t.legend('path', 'Contradiction: no tile fits');
  t.grid('rules', {
    values: Array.from({ length: tiles.length }, (_, a) => Array.from({ length: tiles.length }, (_, b) => (allowed[a] >> b) & 1)),
    row_labels: tiles,
    col_labels: tiles,
  }); // 1: the two tiles may be neighbours
  const world = t.grid('world', { values: Array.from({ length: input.rows }, () => new Array<number>(input.cols).fill(tiles.length)) });
  waveFunctionCollapse(world, t, allowed, input.weights, new Prng(input.seed));
}
