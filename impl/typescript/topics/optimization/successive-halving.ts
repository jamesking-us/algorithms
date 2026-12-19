// Successive halving: give every configuration a small training budget, keep the best scoring part,
// multiply the budget and repeat, so that most of the budget goes to the configurations that look best.
import { Prng, fmath, type Tracer } from '#algoviz';

/**
 * The score a configuration would reach after some epochs of training, without measurement noise:
 * it rises towards `final`, quickly at first, at a rate set by `speed`.
 */
function learningCurve(final: number, speed: number, epochs: number): number {
  return final * (1.0 - fmath.exp(-speed * epochs));
}

/** A score as a whole number, for a bar; never below zero. */
function rounded(score: number): number {
  return score > 0.0 ? Math.trunc(score + 0.5) : 0;
}

/** The configurations in order of score, best first; equal scores keep their order. An insertion sort. */
function ranked(alive: number[], score: number[]): number[] {
  const order = [...alive];
  for (let i = 1; i < order.length; i++) {
    const moving = order[i];
    let j = i;
    while (j > 0 && score[order[j - 1]] < score[moving]) {
      order[j] = order[j - 1];
      j -= 1;
    }
    order[j] = moving;
  }
  return order;
}

/**
 * Run the rungs until one configuration is left. Returns it, the epochs of training spent in all, and
 * the epochs each configuration was given.
 *
 * Training resumes where it stopped, so a configuration that is kept only costs the epochs it has not
 * had yet. At the full budget the best one left wins outright.
 */
export function successiveHalving(finals: number[], speeds: number[], noise: number, keepPercent: number,
  minBudget: number, growth: number, maxBudget: number, prng: Prng,
  t: Tracer): [number, number, number[]] {
  const count = finals.length;
  const bars = t.array('score', new Array<number>(count).fill(0));
  const chart = t.plot('budget', ['successive halving', 'train all fully'], 'rung', 'epochs spent');
  const score = new Array<number>(count).fill(0.0);
  const trained = new Array<number>(count).fill(0); // the epochs each configuration has had
  let alive = [...finals.keys()];
  let budget = minBudget < maxBudget ? minBudget : maxBudget;
  let spent = 0;
  let rung = 0;
  while (true) {
    rung += 1;
    if (alive.length === 1) {
      budget = maxBudget; // the last one left is trained to the end
    }
    t.set('rung', rung);
    t.set('epochs each', budget);
    for (const config of alive) {
      spent += budget - trained[config];
      trained[config] = budget;
      score[config] = learningCurve(finals[config], speeds[config], budget) + noise * prng.nextGaussian();
      bars.set(config, rounded(score[config]));
    }
    t.set('epochs spent', spent);
    chart.add('successive halving', rung, spent);
    chart.add('train all fully', rung, count * maxBudget);
    if (alive.length === 1) {
      break;
    }
    let keep = Math.floor(alive.length * keepPercent / 100);
    if (keep < 1 || budget === maxBudget) {
      keep = 1;
    }
    t.note(`Rung ${rung} is scored. Trained: ${alive.length}, kept: ${keep}, eliminated: ${alive.length - keep}`);
    const order = ranked(alive, score);
    const kept = new Array<boolean>(count).fill(false);
    for (let position = 0; position < keep; position++) {
      kept[order[position]] = true;
    }
    for (const config of alive) {
      if (!kept[config]) {
        bars.mark(config, 'rejected');
      }
    }
    alive = alive.filter((config) => kept[config]);
    if (alive.length === 1 && budget === maxBudget) {
      break;
    }
    budget = budget * growth < maxBudget ? budget * growth : maxBudget;
  }
  bars.mark(alive[0], 'done');
  return [alive[0], spent, trained];
}

interface Input {
  configurations: number[][];
  max_budget: number;
  noise: number;
  keep_percent: number;
  min_budget: number;
  growth: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('rejected', 'Eliminated');
  t.legend('done', 'Winner');
  t.legend('target', 'Best at the full budget');
  const finals = input.configurations.map((config) => config[0]);
  const speeds = input.configurations.map((config) => config[1]);
  const maxBudget = input.max_budget;
  const [winner, spent, trained] = successiveHalving(finals, speeds, input.noise, input.keep_percent,
    input.min_budget, input.growth, maxBudget, new Prng(input.seed), t);

  // What nobody running the search gets to see: every configuration trained to the end, without noise.
  const truth = finals.map((_, config) => learningCurve(finals[config], speeds[config], maxBudget));
  let best = 0;
  for (let config = 1; config < truth.length; config++) {
    if (truth[config] > truth[best]) {
      best = config;
    }
  }
  const reveal = t.array('score at the full budget', truth.map((value) => rounded(value)));
  reveal.mark(best, 'target');
  reveal.mark(winner, 'done');
  const full = finals.length * maxBudget;
  if (winner === best) {
    t.note(`Configuration ${winner} won and is also the best at the full budget. `
      + `The search spent ${spent} epochs; training all ${finals.length} fully takes ${full}`);
  } else {
    t.note(`Configuration ${winner} won with ${rounded(truth[winner])} at the full budget, but configuration `
      + `${best} would have reached ${rounded(truth[best])}: it was eliminated after ${trained[best]} of `
      + `${maxBudget} epochs. `
      + `The search spent ${spent} epochs; training all ${finals.length} fully takes ${full}`);
  }
}
