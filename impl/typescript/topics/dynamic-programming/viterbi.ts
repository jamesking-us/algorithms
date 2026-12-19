// The Viterbi algorithm: the most likely sequence of hidden states behind a sequence of observations.
import type { Tracer } from '#algoviz';

/**
 * Return the cost of the cheapest sequence of states that explains the observations, and that sequence.
 *
 * Every number in the model is a cost: the negative logarithm of a probability, scaled and rounded to a
 * whole number. Adding costs multiplies probabilities, so the cheapest sequence is the most likely one.
 * start[s] is the cost of beginning in state s, transition[r][s] of moving from r to s, and emission[s][o]
 * of seeing symbol o while in state s. There must be at least one observation.
 */
export function viterbi(
  states: string[],
  symbols: string[],
  start: number[],
  transition: number[][],
  emission: number[][],
  observations: number[],
  t: Tracer,
): [number, number[]] {
  const n = states.length;
  const steps = observations.length;
  t.set('observations', observations.map((o) => symbols[o]).join(' '));
  const rowLabels = states.map((state, s) => `${s} ${state[0]}`); // tiles are narrow: a number and an initial
  const colLabels = observations.map((o) => symbols[o][0]);
  const cost = t.table('cost', rowLabels, colLabels); // cost[s][k]: the cheapest way to be in state s at step k
  const source = t.table('from', rowLabels, colLabels); // from[s][k]: the state before s on that cheapest way
  for (let s = 0; s < n; s++) {
    cost.set(s, 0, start[s] + emission[s][observations[0]]);
  }

  for (let k = 1; k < steps; k++) {
    for (let s = 0; s < n; s++) {
      let best = -1;
      let bestFrom = 0;
      for (let r = 0; r < n; r++) { // the cheapest way to arrive in s: through which state r?
        const arrive = cost.get(r, k - 1) + transition[r][s];
        if (best === -1 || arrive < best) { // on a tie the earlier state stays
          best = arrive;
          bestFrom = r;
        }
      }
      cost.set(s, k, best + emission[s][observations[k]]);
      source.set(s, k, bestFrom);
    }
  }

  // The cheapest cell of the last column ends the best sequence.
  let last = 0;
  let total = cost.get(0, steps - 1);
  for (let s = 1; s < n; s++) {
    const ending = cost.get(s, steps - 1);
    if (ending < total) {
      last = s;
      total = ending;
    }
  }
  t.set('total cost', total);

  // Walk back along the from-table: each cell names the state before it.
  const path = new Array<number>(steps).fill(0);
  let state = last;
  for (let k = steps - 1; k >= 0; k--) {
    path[k] = state;
    cost.mark(state, k, 'path');
    if (k > 0) {
      state = source.get(state, k);
    }
  }
  t.set('states', path.map((s) => states[s]).join(' '));
  return [total, path];
}

interface Input {
  states: string[];
  symbols: string[];
  start: number[];
  transition: number[][];
  emission: number[][];
  observations: number[];
}

export function run(input: Input, t: Tracer): void {
  viterbi(input.states, input.symbols, input.start, input.transition, input.emission, input.observations, t);
}
