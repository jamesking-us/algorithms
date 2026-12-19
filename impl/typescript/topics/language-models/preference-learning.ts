// Learning from preferences. A labeller is shown two answers at a time and says which is better. A reward
// model gives every answer a score r and is fitted by gradient ascent on the Bradley-Terry likelihood, in which
// answer w beats answer l with probability sigmoid(r_w - r_l). Direct preference optimisation (DPO) skips the
// reward model: it moves a policy, here a softmax over the same answers, so that the preferred answer of each
// pair gains probability relative to a frozen reference policy; beta sets how far from the reference it may go.
//
// The labeller is scripted: each answer has a hidden quality, and a comparison prefers the answer whose quality
// (plus, for a biased labeller, a bonus per word of length) is higher after Gaussian noise from the shared
// generator. The fitting and the DPO updates are the real computations, on five answers.
import { fmath, Prng, type TracedGrid, type TracedPlot, type Tracer } from '#algoviz';

const QUALITY = 0; // the first columns of the answers table; one policy column per beta
const LENGTH = 1;
const REWARD = 2;
const REFERENCE = 3;

/** The number to two decimal places without trailing zeros, written the same way in every language. */
function decimal(value: number): string {
  const hundredths = Math.trunc(Math.abs(value) * 100.0 + 0.5);
  let text = String(Math.floor(hundredths / 100));
  if (hundredths % 100 !== 0) {
    text += '.' + String(Math.floor((hundredths % 100) / 10));
    if (hundredths % 10 !== 0) {
      text += String(hundredths % 10);
    }
  }
  return value < 0.0 && hundredths > 0 ? '-' + text : text;
}

/** Probabilities proportional to exp(logit). The largest is subtracted first so exp cannot overflow. */
function softmax(logits: number[]): number[] {
  let top = logits[0];
  for (const value of logits) {
    if (value > top) {
      top = value;
    }
  }
  const weights = logits.map((value) => fmath.exp(value - top));
  let total = 0.0;
  for (const weight of weights) {
    total += weight;
  }
  return weights.map((weight) => weight / total);
}

/** The answers from the highest score to the lowest; equal scores keep their order. */
function orderBy(scores: number[]): number[] {
  const order: number[] = [];
  for (let i = 0; i < scores.length; i++) {
    let k = order.length;
    while (k > 0 && scores[order[k - 1]] < scores[i]) {
      k -= 1;
    }
    order.splice(k, 0, i);
  }
  return order;
}

/** The scripted labeller: pick two different answers and return (preferred, other). */
function label(prng: Prng, quality: number[], length: number[], noise: number, lengthBias: number): [number, number] {
  const n = quality.length;
  const i = prng.nextInt(n);
  let j = prng.nextInt(n - 1);
  if (j >= i) {
    j += 1;
  }
  let gap = quality[i] + lengthBias * length[i] - (quality[j] + lengthBias * length[j]);
  gap += noise * prng.nextGaussian();
  return gap > 0.0 ? [i, j] : [j, i];
}

/** Gradient ascent on the mean log-likelihood of the preferences under the Bradley-Terry model. */
function fitRewards(
  pairs: [number, number][],
  n: number,
  epochs: number,
  rate: number,
  chart: TracedPlot,
  names: string[],
  every: number,
): number[] {
  const reward = new Array<number>(n).fill(0.0);
  for (let epoch = 1; epoch <= epochs; epoch++) {
    const gradient = new Array<number>(n).fill(0.0);
    for (const [winner, loser] of pairs) {
      const push = 1.0 - fmath.sigmoid(reward[winner] - reward[loser]); // how surprised the model still is
      gradient[winner] += push;
      gradient[loser] -= push;
    }
    for (let k = 0; k < n; k++) {
      reward[k] += (rate * gradient[k]) / pairs.length;
    }
    if (epoch % every === 0 || epoch === 1) {
      for (let k = 0; k < n; k++) {
        chart.add(names[k], epoch, reward[k]);
      }
    }
  }
  return reward;
}

/** DPO on a softmax policy over the answers, starting from the reference. For a pair (w, l) the margin is
 * beta times how much more the policy favours w over l than the reference does; the loss is -log sigmoid(margin).
 * The table shows the policy after epochs 1, 2, 4, 8 and so on: a small beta needs many more epochs. */
function trainDpo(
  pairs: [number, number][],
  reference: number[],
  beta: number,
  epochs: number,
  rate: number,
  table: TracedGrid,
  column: number,
): number[] {
  const n = reference.length;
  const logits = [...reference];
  let shown = 1; // the next epoch after which the table is brought up to date
  for (let epoch = 1; epoch <= epochs; epoch++) {
    const gradient = new Array<number>(n).fill(0.0);
    for (const [winner, loser] of pairs) {
      const margin = beta * (logits[winner] - logits[loser] - (reference[winner] - reference[loser]));
      const push = beta * (1.0 - fmath.sigmoid(margin));
      gradient[winner] += push;
      gradient[loser] -= push;
    }
    for (let k = 0; k < n; k++) {
      logits[k] += (rate * gradient[k]) / pairs.length;
    }
    if (epoch === shown || epoch === epochs) {
      const policy = softmax(logits);
      for (let k = 0; k < n; k++) {
        table.setReal(k, column, policy[k]);
      }
      shown *= 2;
    }
  }
  return softmax(logits);
}

/** A probability as a whole number of percent, rounded to the nearest. */
function percent(p: number): number {
  return Math.trunc(p * 100.0 + 0.5);
}

function ranking(order: number[], names: string[]): string {
  return order.map((k) => names[k]).join(' > ');
}

interface Answer {
  name: string;
  text: string;
  quality: number;
  length: number;
}

interface Input {
  answers: Answer[];
  betas: number[];
  seed: number;
  reference: number[];
  comparisons: number;
  noise: number;
  length_bias: number;
  show_every: number;
  epochs: number;
  rate: number;
  dpo_epochs: number;
  dpo_rate: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('done', 'Ranked as truly');
  t.legend('rejected', 'Ranked out of place');
  const answers = input.answers;
  const n = answers.length;
  const names = answers.map((a) => a.name);
  const quality = answers.map((a) => a.quality);
  const length = answers.map((a) => a.length);
  const betas = input.betas;
  const prng = new Prng(input.seed);
  const wins = t.table('wins', names, names);
  const columns = ['quality', 'length', 'reward', 'reference', ...betas.map((b) => `policy beta=${decimal(b)}`)];
  const table = t.table(
    'answers',
    answers.map((a) => `${a.name}: ${a.text}`),
    columns,
  );
  const reference = [...input.reference];
  const start = softmax(reference);
  for (let k = 0; k < n; k++) {
    table.setReal(k, QUALITY, quality[k]);
    table.set(k, LENGTH, length[k]);
    table.setReal(k, REFERENCE, start[k]);
  }
  const counts = Array.from({ length: n }, () => new Array<number>(n).fill(0));
  const pairs: [number, number][] = [];
  for (let c = 0; c < input.comparisons; c++) {
    const [winner, loser] = label(prng, quality, length, input.noise, input.length_bias);
    pairs.push([winner, loser]);
    counts[winner][loser] += 1;
    wins.set(winner, loser, counts[winner][loser]);
  }
  const chart = t.plot('reward model', names, 'epoch', 'reward');
  const every = input.show_every;
  const reward = fitRewards(pairs, n, input.epochs, input.rate, chart, names, every);
  const learned = orderBy(reward);
  const truth = orderBy(quality);
  for (let place = 0; place < n; place++) {
    table.setReal(learned[place], REWARD, reward[learned[place]]);
    table.mark(learned[place], REWARD, learned[place] === truth[place] ? 'done' : 'rejected');
  }
  const same = learned.every((k, place) => k === truth[place]);
  const verdict = same ? 'the same order' : 'a different order';
  t.note(`Rewards rank the answers ${ranking(learned, names)}; their hidden quality ranks them ${ranking(truth, names)}: ${verdict}`);
  for (let b = 0; b < betas.length; b++) {
    const beta = betas[b];
    const policy = trainDpo(pairs, reference, beta, input.dpo_epochs, input.dpo_rate, table, REFERENCE + 1 + b);
    // The policy DPO aims at, if the reward model is right: the reference reweighted by exp(reward / beta).
    const target = softmax(reference.map((r, k) => r + reward[k] / beta));
    const top = orderBy(policy)[0];
    t.note(
      `DPO with beta = ${decimal(beta)}: the policy gives ${names[top]} ${percent(policy[top])}% ` +
        `(the reference gave ${percent(start[top])}%). Reweighting the reference by exp(reward / beta) ` +
        `predicts ${percent(target[top])}%`,
    );
  }
}
