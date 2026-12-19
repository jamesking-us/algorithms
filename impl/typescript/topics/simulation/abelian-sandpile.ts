// Abelian sandpile: drop grains one at a time; a cell holding four or more topples, one grain to each neighbour.
//
// A toppling can push neighbours to four in turn, so one grain may set off an avalanche. Grains
// pushed over the edge of the grid are lost, which is why every avalanche ends. The pile it settles
// into does not depend on the order in which unstable cells topple: that is what "abelian" means.
import { Prng, type TracedGrid, type TracedPlot, type TracedQueue, type Tracer } from '#algoviz';

const SHADES = ['idle', 'tree', 'done', 'frontier']; // 0, 1, 2 and 3 grains; four or more is unstable
const STEPS: [number, number][] = [[-1, 0], [0, 1], [1, 0], [0, -1]];

function shade(height: number): string {
  return height < 4 ? SHADES[height] : 'path';
}

/** Write a cell's new height, coloured by how many grains it holds. */
function place(pile: TracedGrid, r: number, c: number, height: number): void {
  pile.set(r, c, height);
  pile.mark(r, c, shade(height));
}

/** Drop one grain on (r, c) and topple until no cell holds four. Returns the topplings and the grains lost. */
function addGrain(pile: TracedGrid, unstable: TracedQueue<number>, r: number, c: number): [number, number] {
  let height = pile.value(r, c) + 1;
  place(pile, r, c, height);
  if (height === 4) {
    unstable.push(pile.cell(r, c));
  }
  let topplings = 0;
  let lost = 0;
  while (!unstable.empty()) {
    const cell = unstable.pop();
    r = pile.row(cell);
    c = pile.col(cell);
    height = pile.value(r, c) - 4;
    place(pile, r, c, height);
    topplings++;
    for (const [dr, dc] of STEPS) {
      const nr = r + dr;
      const nc = c + dc;
      if (!(0 <= nr && nr < pile.rows() && 0 <= nc && nc < pile.cols())) {
        lost++; // over the edge: this grain leaves the pile
        continue;
      }
      const grown = pile.value(nr, nc) + 1;
      place(pile, nr, nc, grown);
      if (grown === 4) {
        unstable.push(pile.cell(nr, nc));
      }
    }
    if (height >= 4) {
      unstable.push(cell); // it still holds four or more: it topples again later
    }
  }
  return [topplings, lost];
}

function heights(pile: TracedGrid): number[][] {
  const result: number[][] = [];
  for (let r = 0; r < pile.rows(); r++) {
    const row: number[] = [];
    for (let c = 0; c < pile.cols(); c++) {
      row.push(pile.value(r, c));
    }
    result.push(row);
  }
  return result;
}

/** Drop `grains` grains, at the centre or, given a Prng, on random cells. Returns the grains lost.
 *
 * The first `detailed` grains are shown toppling by toppling. After that the pile is shown
 * every `showEvery` grains: only the cells that changed are redrawn. */
function sandpile(
  pile: TracedGrid,
  unstable: TracedQueue<number>,
  chart: TracedPlot,
  t: Tracer,
  grains: number,
  prng: Prng | null,
  detailed: number,
  showEvery: number,
): number {
  for (let r = 0; r < pile.rows(); r++) {
    for (let c = 0; c < pile.cols(); c++) {
      if (pile.value(r, c) > 0) {
        pile.mark(r, c, shade(pile.value(r, c)));
      }
    }
  }
  let shown: number[][] = []; // what the picture shows while recording is paused
  let avalanches: [number, number][] = []; // (grain, topplings), charted when the pile is next shown
  let lost = 0;
  for (let grain = 1; grain <= grains; grain++) {
    if (grain === detailed + 1) {
      t.note(`Skipping ahead: from here on the pile is shown every ${showEvery} grains.`);
      shown = heights(pile);
      t.pause();
    }
    let r = Math.floor(pile.rows() / 2);
    let c = Math.floor(pile.cols() / 2);
    if (prng !== null) {
      r = prng.nextInt(pile.rows());
      c = prng.nextInt(pile.cols());
    }
    const [topplings, fallen] = addGrain(pile, unstable, r, c);
    lost += fallen;
    if (topplings > 0) {
      avalanches.push([grain, topplings]);
    }
    if (grain > detailed) {
      if (grain % showEvery !== 0 && grain !== grains) {
        continue;
      }
      t.resume();
      for (let rr = 0; rr < pile.rows(); rr++) {
        for (let cc = 0; cc < pile.cols(); cc++) {
          if (pile.value(rr, cc) !== shown[rr][cc]) {
            place(pile, rr, cc, pile.value(rr, cc));
          }
        }
      }
      shown = heights(pile);
    }
    for (const [when, size] of avalanches) {
      chart.add('topplings', when, size);
    }
    avalanches = [];
    t.set('grains dropped', grain);
    t.set('topplings', topplings);
    t.set('grains lost', lost);
    if (grain > detailed) {
      t.pause();
    }
  }
  t.resume();
  return lost;
}

interface Input {
  size: number;
  grains: number;
  drop: string;
  start?: string;
  seed?: number;
  detailed: number;
  show_every: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('tree', '1 grain');
  t.legend('done', '2 grains');
  t.legend('frontier', '3 grains');
  t.legend('path', 'Unstable: 4 or more');
  const n = input.size;
  const prng = input.seed !== undefined ? new Prng(input.seed) : null;
  let start: number[][] = Array.from({ length: n }, () => new Array<number>(n).fill(0));
  if (input.start === 'random' && prng !== null) {
    start = [];
    for (let r = 0; r < n; r++) {
      const row: number[] = [];
      for (let c = 0; c < n; c++) {
        row.push(prng.nextInt(4));
      }
      start.push(row);
    }
  }
  const pile = t.grid('pile', { values: start });
  const unstable = t.queue('unstable', 'pile');
  const chart = t.plot('avalanches', ['topplings'], 'grain', 'topplings');
  sandpile(pile, unstable, chart, t, input.grains, input.drop === 'random' ? prng : null, input.detailed, input.show_every);
}
