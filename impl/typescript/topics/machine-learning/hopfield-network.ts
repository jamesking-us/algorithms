// Hopfield network: store a few binary pictures in the weights between every pair of units, then recall one from a damaged copy.
//
// Each unit is +1 or -1. Hebbian storage sets the weight between units i and j to the sum, over the stored
// patterns, of x_i * x_j: units that agree in the patterns excite each other, units that disagree inhibit
// each other. (Textbooks often divide by the number of units; that changes no sign, so no decision.) Recall updates one unit at a time, in a random order: the unit takes
// the sign of its input, the weighted sum of all the others. Each such update can only lower the energy
// E = -1/2 * sum of w_ij * s_i * s_j, so the state slides downhill until no unit wants to change.
import { Prng, type TracedGrid, type TracedPlot, type Tracer } from '#algoviz';

/** The state a unit's cell is drawn in: on or off. */
function stateOf(unit: number): string {
  return unit === 1 ? 'frontier' : 'visited'; // on, off
}

/** Hebbian learning: w_ij is the sum over the patterns of x_i * x_j, and no unit connects to itself. */
function store(patterns: number[][]): number[][] {
  const units = patterns[0].length;
  const weights: number[][] = [];
  for (let i = 0; i < units; i++) {
    weights.push(new Array<number>(units).fill(0));
  }
  for (let i = 0; i < units; i++) {
    for (let j = 0; j < units; j++) {
      if (i !== j) {
        let total = 0;
        for (const pattern of patterns) {
          total += pattern[i] * pattern[j];
        }
        weights[i][j] = total;
      }
    }
  }
  return weights;
}

/** The input to unit i: the weighted sum of every other unit's state. */
function field(weights: number[][], state: number[], i: number): number {
  let total = 0;
  for (let j = 0; j < state.length; j++) {
    total += weights[i][j] * state[j];
  }
  return total;
}

/** E = -1/2 * sum over i and j of w_ij * s_i * s_j. Stored patterns sit at the bottom of valleys. */
function energy(weights: number[][], state: number[]): number {
  let total = 0;
  for (let i = 0; i < state.length; i++) {
    total += state[i] * field(weights, state, i);
  }
  return Math.floor(-total / 2); // the sum counts every pair twice, so it is even
}

/** Update units one at a time until a whole sweep changes nothing. Returns the number of sweeps made. */
function recall(
  weights: number[][],
  state: number[],
  picture: TracedGrid,
  chart: TracedPlot,
  t: Tracer,
  maxSweeps: number,
  prng: Prng,
): number {
  const units = state.length;
  const cols = picture.cols();
  let updates = 0;
  for (let sweep = 1; sweep <= maxSweeps; sweep++) {
    t.set('sweep', sweep);
    const order: number[] = [];
    for (let i = 0; i < units; i++) {
      order.push(i);
    }
    prng.shuffle(order); // asynchronous: a fresh random order every sweep
    let flips = 0;
    for (const i of order) {
      picture.get(Math.floor(i / cols), i % cols);
      const h = field(weights, state, i);
      let wanted = state[i];
      if (h > 0) {
        wanted = 1;
      } else if (h < 0) {
        wanted = -1; // an input of exactly 0 leaves the unit as it is
      }
      updates += 1;
      if (wanted !== state[i]) {
        state[i] = wanted;
        picture.mark(Math.floor(i / cols), i % cols, stateOf(wanted));
        flips += 1;
        chart.add('energy', updates, energy(weights, state));
      }
    }
    t.set('flips', flips);
    if (flips === 0) {
      t.note('A whole sweep changed nothing: the state is a minimum of the energy');
      return sweep;
    }
  }
  return maxSweeps;
}

/** A picture of '#' (on, +1) and '.' (off, -1), read row by row. */
function toUnits(rows: string[]): number[] {
  const units: number[] = [];
  for (const row of rows) {
    for (const ch of row) {
      units.push(ch === '#' ? 1 : -1);
    }
  }
  return units;
}

interface Input {
  patterns: string[][];
  start: string[];
  max_sweeps: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'On (+1)');
  t.legend('visited', 'Off (-1)');
  const patterns = input.patterns.map(toUnits);
  const rows = input.start.length;
  const cols = input.start[0].length;
  const blank = { cells: new Array<string>(rows).fill('.'.repeat(cols)) };
  for (let p = 0; p < patterns.length; p++) {
    const shown = t.grid('pattern ' + String(p + 1), blank);
    for (let i = 0; i < rows * cols; i++) {
      if (patterns[p][i] === 1) {
        shown.mark(Math.floor(i / cols), i % cols, stateOf(1));
      }
    }
  }
  const weights = store(patterns);
  t.note(`Stored ${patterns.length} patterns: each weight is the sum of x_i * x_j over them`);

  const state = toUnits(input.start);
  const picture = t.grid('state', blank);
  for (let i = 0; i < rows * cols; i++) {
    picture.mark(Math.floor(i / cols), i % cols, stateOf(state[i]));
  }
  const chart = t.plot('energy', ['energy'], 'update', 'energy');
  chart.add('energy', 0, energy(weights, state));
  recall(weights, state, picture, chart, t, input.max_sweeps, new Prng(input.seed));

  // Which stored pattern, if any, came back? A pattern's negative is a minimum too.
  for (let p = 0; p < patterns.length; p++) {
    let overlap = 0;
    for (let i = 0; i < state.length; i++) {
      overlap += state[i] * patterns[p][i];
    }
    t.set('overlap ' + String(p + 1), overlap);
    if (overlap === state.length) {
      t.note(`Recalled pattern ${p + 1} exactly`);
    } else if (overlap === -state.length) {
      t.note(`Recalled the negative of pattern ${p + 1}: flipping every unit leaves the energy unchanged`);
    }
  }
}
