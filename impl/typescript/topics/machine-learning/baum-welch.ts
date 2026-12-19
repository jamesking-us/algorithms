// Baum-Welch: learn the probabilities of a hidden Markov model from a sequence of observations alone.
//
// Each round is one step of expectation-maximisation. The forward table holds alpha[s][t], the probability of
// the first t + 1 observations ending in state s; the backward table holds beta[s][t], the probability of the
// rest given state s at step t. Their product, divided by the probability of the whole sequence, is how likely
// state s was at step t. Adding these up gives expected counts: how often each state started the sequence,
// moved to each state, and showed each symbol. Dividing the counts by their totals gives the new model. The
// probability of the observations can only go up from one round to the next.
import { fmath, type TracedGrid, type TracedPlot, type Tracer } from '#algoviz';

/** start[s], transition[r][s] and emission[s][o], kept in one table: one row per state. */
class Model {
  readonly table: TracedGrid;
  readonly n: number;
  readonly m: number;

  constructor(table: TracedGrid, states: number, symbols: number) {
    this.table = table;
    this.n = states;
    this.m = symbols;
  }

  start(s: number): number {
    return this.table.realValue(s, 0);
  }

  transition(r: number, s: number): number {
    return this.table.realValue(r, 1 + s);
  }

  emission(s: number, o: number): number {
    return this.table.realValue(s, 1 + this.n + o);
  }
}

/** alpha[s][t] = P(o_0 .. o_t, state s at t). Returns P(all observations). */
function forward(model: Model, alpha: TracedGrid, observations: number[]): number {
  for (let s = 0; s < model.n; s++) {
    alpha.setReal(s, 0, model.start(s) * model.emission(s, observations[0]));
  }
  for (let t = 1; t < observations.length; t++) {
    for (let s = 0; s < model.n; s++) {
      let total = 0.0;
      for (let r = 0; r < model.n; r++) {
        total += alpha.realValue(r, t - 1) * model.transition(r, s);
      }
      alpha.setReal(s, t, total * model.emission(s, observations[t]));
    }
  }
  let likelihood = 0.0;
  for (let s = 0; s < model.n; s++) {
    likelihood += alpha.realValue(s, observations.length - 1);
  }
  return likelihood;
}

/** beta[s][t] = P(o_t+1 .. o_T-1 | state s at t). */
function backward(model: Model, beta: TracedGrid, observations: number[]): void {
  const last = observations.length - 1;
  for (let s = 0; s < model.n; s++) {
    beta.setReal(s, last, 1.0);
  }
  for (let t = last - 1; t >= 0; t--) {
    for (let s = 0; s < model.n; s++) {
      let total = 0.0;
      for (let r = 0; r < model.n; r++) {
        total += model.transition(s, r) * model.emission(r, observations[t + 1]) * beta.realValue(r, t + 1);
      }
      beta.setReal(s, t, total);
    }
  }
}

/** Fill the counts table, laid out like the model: expected starts, moves and emissions of each state. */
function expectedCounts(
  model: Model,
  alpha: TracedGrid,
  beta: TracedGrid,
  counts: TracedGrid,
  observations: number[],
  likelihood: number,
): void {
  const n = model.n;
  for (let s = 0; s < n; s++) {
    counts.setReal(s, 0, (alpha.realValue(s, 0) * beta.realValue(s, 0)) / likelihood);
  }
  for (let r = 0; r < n; r++) {
    for (let s = 0; s < n; s++) {
      let total = 0.0; // expected number of moves r -> s: the sum over t of xi_t(r, s)
      for (let t = 0; t < observations.length - 1; t++) {
        total +=
          alpha.realValue(r, t) * model.transition(r, s) * model.emission(s, observations[t + 1]) * beta.realValue(s, t + 1);
      }
      counts.setReal(r, 1 + s, total / likelihood);
    }
  }
  for (let s = 0; s < n; s++) {
    for (let o = 0; o < model.m; o++) {
      let total = 0.0; // expected number of times state s shows symbol o: the sum of gamma_t(s) where o_t = o
      for (let t = 0; t < observations.length; t++) {
        if (observations[t] === o) {
          total += alpha.realValue(s, t) * beta.realValue(s, t);
        }
      }
      counts.setReal(s, 1 + n + o, total / likelihood);
    }
  }
}

/** Each part of each row of the model becomes the matching counts divided by their total. */
function reEstimate(model: Model, counts: TracedGrid): void {
  const n = model.n;
  let starts = 0.0;
  for (let s = 0; s < n; s++) {
    starts += counts.realValue(s, 0);
  }
  for (let s = 0; s < n; s++) {
    model.table.setReal(s, 0, counts.realValue(s, 0) / starts);
  }
  const parts: [number, number][] = [
    [1, 1 + n],
    [1 + n, 1 + n + model.m],
  ];
  for (const [lo, hi] of parts) {
    for (let s = 0; s < n; s++) {
      let total = 0.0;
      for (let c = lo; c < hi; c++) {
        total += counts.realValue(s, c);
      }
      if (total === 0.0) {
        continue; // the state is never visited: keep its old probabilities
      }
      for (let c = lo; c < hi; c++) {
        model.table.setReal(s, c, counts.realValue(s, c) / total);
      }
    }
  }
}

/** Run the rounds; show the first `shown` in full and only the log-likelihood of the others. */
function baumWelch(
  model: Model,
  alpha: TracedGrid,
  beta: TracedGrid,
  counts: TracedGrid,
  chart: TracedPlot,
  t: Tracer,
  observations: number[],
  rounds: number,
  shown: number,
): number {
  let logLikelihood = 0.0;
  for (let round = 1; round <= rounds; round++) {
    if (round > shown) {
      t.pause();
    }
    const likelihood = forward(model, alpha, observations);
    logLikelihood = fmath.log(likelihood);
    t.resume();
    chart.add('log-likelihood', round - 1, logLikelihood);
    t.set('log-likelihood', logLikelihood);
    if (round > shown) {
      t.pause();
    }
    backward(model, beta, observations);
    expectedCounts(model, alpha, beta, counts, observations, likelihood);
    reEstimate(model, counts);
    t.resume();
    t.set('round', round);
    if (round === shown && rounds > shown) {
      t.note('Skipping ahead: from here on only the log-likelihood is shown');
    }
  }
  for (let r = 0; r < model.n; r++) { // the model as it ends up, after the rounds that were not shown
    for (let c = 0; c < model.table.cols(); c++) {
      model.table.setReal(r, c, model.table.realValue(r, c));
    }
  }
  logLikelihood = fmath.log(forward(model, alpha, observations));
  chart.add('log-likelihood', rounds, logLikelihood);
  t.set('log-likelihood', logLikelihood);
  return logLikelihood;
}

interface Input {
  states: string[];
  symbols: string[];
  observations: number[];
  start: number[];
  transition: number[][];
  emission: number[][];
  rounds: number;
  shown: number;
}

export function run(input: Input, t: Tracer): void {
  const states = input.states;
  const symbols = input.symbols;
  const observations = input.observations;
  const n = states.length;
  const rows = [...states];
  const columns = ['start', ...states.map((state) => `to ${state[0]}`), ...symbols.map((symbol) => `shows ${symbol}`)];
  const values: number[][] = [];
  for (let s = 0; s < n; s++) {
    values.push([input.start[s], ...input.transition[s], ...input.emission[s]]);
  }
  t.set('observations', observations.map((o) => symbols[o]).join(' '));
  const table = t.grid('model', { values, row_labels: rows, col_labels: columns });
  const steps = observations.map((o) => symbols[o][0]);
  const alpha = t.table('forward', rows, steps);
  const beta = t.table('backward', rows, steps);
  const counts = t.table('expected counts', rows, columns);
  const chart = t.plot('training', ['log-likelihood'], 'round', 'log P(observations)');
  baumWelch(new Model(table, n, symbols.length), alpha, beta, counts, chart, t, observations, input.rounds, input.shown);
}
