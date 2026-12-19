// Diffusion-limited aggregation: random walkers that stick to a growing cluster build a branching tree.
//
// Start with a seed. Release a walker at a random cell on the edge of the grid and let it step to a random
// neighbouring cell until it lands next to the cluster; there it sticks (with some probability; otherwise
// it walks on) and becomes part of the cluster. A walker that steps off the grid is lost. Tips of the
// cluster catch walkers before they can reach the fjords between the branches, so the tips grow fastest.
import { Prng, type TracedGrid, type Tracer } from '#algoviz';

const STEPS: [number, number][] = [[-1, 0], [0, 1], [1, 0], [0, -1]];

/** The cells on the edge of the grid, clockwise from the top left corner. */
function border(rows: number, cols: number): [number, number][] {
  const cells: [number, number][] = [];
  for (let c = 0; c < cols; c++) {
    cells.push([0, c]);
  }
  for (let r = 1; r < rows; r++) {
    cells.push([r, cols - 1]);
  }
  if (rows > 1) {
    for (let c = cols - 2; c > -1; c--) {
      cells.push([rows - 1, c]);
    }
  }
  if (cols > 1) {
    for (let r = rows - 2; r > 0; r--) {
      cells.push([r, 0]);
    }
  }
  return cells;
}

/** Whether a cell next to (r, c) belongs to the cluster. */
function touches(stuck: boolean[][], r: number, c: number): boolean {
  for (const [dr, dc] of STEPS) {
    const rr = r + dr;
    const cc = c + dc;
    if (0 <= rr && rr < stuck.length && 0 <= cc && cc < stuck[0].length && stuck[rr][cc]) {
      return true;
    }
  }
  return false;
}

/** Follow one walker from `start`. Returns where it stuck and the steps it took, or null if it was lost. */
function walk(
  grid: TracedGrid,
  stuck: boolean[][],
  start: [number, number],
  stickiness: number,
  prng: Prng,
): [number, number, number] | null {
  let [r, c] = start;
  let steps = 0;
  grid.mark(r, c, 'active');
  while (true) {
    if (touches(stuck, r, c) && (stickiness >= 1.0 || prng.nextDouble() < stickiness)) {
      return [r, c, steps];
    }
    const [dr, dc] = STEPS[prng.nextInt(4)];
    steps++;
    if (0 <= r + dr && r + dr < grid.rows() && 0 <= c + dc && c + dc < grid.cols() && stuck[r + dr][c + dc]) {
      continue; // the cluster is solid: the walker stays where it is
    }
    grid.mark(r, c, 'idle');
    r = r + dr;
    c = c + dc;
    if (!(0 <= r && r < grid.rows() && 0 <= c && c < grid.cols())) {
      return null;
    }
    grid.mark(r, c, 'active');
  }
}

/** Grow the cluster from the seeds, releasing walkers from random cells of `release`, until `particles`
 * walkers have stuck or one sticks on a release cell. Only the first `detailed` walkers are followed step by
 * step; after that only where each one sticks is shown. */
function aggregate(
  grid: TracedGrid,
  t: Tracer,
  seeds: [number, number][],
  release: [number, number][],
  particles: number,
  stickiness: number,
  detailed: number,
  prng: Prng,
): boolean[][] {
  const stuck = Array.from({ length: grid.rows() }, () => new Array<boolean>(grid.cols()).fill(false));
  for (const [r, c] of seeds) {
    stuck[r][c] = true;
    grid.mark(r, c, 'pivot');
  }
  let released = 0;
  let count = 0;
  while (count < particles) {
    if (released === detailed) {
      t.note('From here on only where each walker sticks is shown; the walks themselves are skipped.');
    }
    if (released >= detailed) {
      t.pause();
    }
    released++;
    const end = walk(grid, stuck, release[prng.nextInt(release.length)], stickiness, prng);
    if (end === null) {
      // lost off the edge
      t.set('walkers released', released); // not shown while paused
      t.resume();
      continue;
    }
    t.resume();
    t.set('walkers released', released);
    const [r, c, steps] = end;
    stuck[r][c] = true;
    count++;
    grid.set(r, c, count);
    grid.mark(r, c, 'done');
    t.set('stuck', count);
    t.set('steps', steps);
    if (release.some(([rr, cc]) => rr === r && cc === c)) {
      t.note('The cluster has reached the cells where walkers start: from now on they would stick at once. Stop.');
      break;
    }
  }
  return stuck;
}

interface Input {
  rows: number;
  cols: number;
  seed: string;
  particles: number;
  stickiness: number;
  detailed: number;
  random: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('pivot', 'Seed');
  t.legend('done', 'Stuck: part of the cluster');
  t.legend('active', 'Walker');
  const rows = input.rows;
  const cols = input.cols;
  const grid = t.grid('world', { cells: new Array<string>(rows).fill('.'.repeat(cols)) });
  let seeds: [number, number][];
  let release: [number, number][];
  if (input.seed === 'centre') {
    // walkers start anywhere on the edge
    seeds = [[Math.floor(rows / 2), Math.floor(cols / 2)]];
    release = border(rows, cols);
  } else {
    // the bottom row, like frost growing on a window ledge; walkers start on the top row
    seeds = [];
    release = [];
    for (let c = 0; c < cols; c++) {
      seeds.push([rows - 1, c]);
      release.push([0, c]);
    }
  }
  aggregate(grid, t, seeds, release, input.particles, input.stickiness, input.detailed, new Prng(input.random));
}
