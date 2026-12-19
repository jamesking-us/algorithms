// PPO's clipped objective on a three-armed bandit. A policy (a softmax over one preference per arm) collects a
// batch of pulls; each pull's advantage is its reward minus the batch's average. Then several epochs of gradient
// ascent reuse that one batch. Every step weighs a pull by the probability ratio new policy / old policy, which
// starts at 1 and drifts as the policy changes. Without clipping nothing stops the drift: a lucky batch can push
// the policy onto one arm so hard that it never tries the others again. The clipped objective takes the smaller of
// ratio * advantage and clip(ratio, 1 - epsilon, 1 + epsilon) * advantage, so once a pull's ratio has left the band
// in the direction its advantage favours, that pull stops pushing.
//
// The bandit's rewards are scripted (a mean per arm plus Gaussian noise from the shared generator); the policy,
// the ratios and the updates are the real computation.
import { Prng, fmath, type Tracer } from '#algoviz';

// The columns of the batch table.
const MEAN = 0;
const TAKEN = 1;
const ADVANTAGE = 2;
const OLD = 3;
const NEW = 4;
const RATIO = 5;

/** Probabilities proportional to exp(preference). The largest is subtracted first so exp cannot overflow. */
function softmax(preferences: number[]): number[] {
  let top = preferences[0];
  for (const value of preferences) {
    if (value > top) {
      top = value;
    }
  }
  const weights = preferences.map((value) => fmath.exp(value - top));
  let total = 0.0;
  for (const weight of weights) {
    total += weight;
  }
  return weights.map((weight) => weight / total);
}

/** The arm whose slice of [0, 1) contains u, the slices being as wide as the probabilities. */
function sample(probabilities: number[], u: number): number {
  let edge = 0.0;
  for (let arm = 0; arm < probabilities.length - 1; arm++) {
    edge += probabilities[arm];
    if (u < edge) {
      return arm;
    }
  }
  return probabilities.length - 1;
}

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

/** The average reward the policy would earn: known here because the bandit is scripted. */
function expectedReturn(policy: number[], means: number[]): number {
  let total = 0.0;
  for (let arm = 0; arm < policy.length; arm++) {
    total += policy[arm] * means[arm];
  }
  return total;
}

/** One training run. `epsilon` null means the plain, unclipped surrogate objective. */
class Learner {
  readonly means: number[];
  readonly noise: number;
  readonly epsilon: number | null;
  readonly rate: number;
  readonly prng: Prng;
  readonly preference: number[];

  constructor(means: number[], noise: number, epsilon: number | null, rate: number, prng: Prng) {
    this.means = means;
    this.noise = noise;
    this.epsilon = epsilon;
    this.rate = rate;
    this.prng = prng;
    this.preference = new Array<number>(means.length).fill(0.0);
  }

  /** Pull `size` arms from the current policy. Returns the arms and their advantages. */
  collect(size: number): [number[], number[]] {
    const policy = softmax(this.preference);
    const arms: number[] = [];
    const rewards: number[] = [];
    for (let i = 0; i < size; i++) {
      const arm = sample(policy, this.prng.nextDouble());
      arms.push(arm);
      rewards.push(this.means[arm] + this.noise * this.prng.nextGaussian());
    }
    let average = 0.0;
    for (const reward of rewards) {
      average += reward;
    }
    average /= size;
    return [arms, rewards.map((reward) => reward - average)];
  }

  /** One step of gradient ascent on the surrogate objective over the whole batch. */
  epoch(arms: number[], advantages: number[], old: number[]): void {
    const policy = softmax(this.preference);
    const gradient = new Array<number>(policy.length).fill(0.0);
    for (let i = 0; i < arms.length; i++) {
      const arm = arms[i];
      const advantage = advantages[i];
      const ratio = policy[arm] / old[arm];
      if (this.epsilon !== null) {
        if (advantage > 0.0 && ratio > 1.0 + this.epsilon) {
          continue; // clipped: this pull has pushed its arm up enough
        }
        if (advantage < 0.0 && ratio < 1.0 - this.epsilon) {
          continue; // clipped: this pull has pushed its arm down enough
        }
      }
      // d(ratio)/d preference(k) = ratio * (1 if k is the arm pulled, else 0, minus policy[k])
      for (let k = 0; k < policy.length; k++) {
        gradient[k] += advantage * ratio * ((k === arm ? 1.0 : 0.0) - policy[k]);
      }
    }
    for (let k = 0; k < policy.length; k++) {
      this.preference[k] += (this.rate * gradient[k]) / arms.length;
    }
  }
}

/** The arm the policy pulls most often; the first of them if several tie. */
function mostLikely(policy: number[]): number {
  let top = 0;
  for (let arm = 0; arm < policy.length; arm++) {
    if (policy[arm] > policy[top]) {
      top = arm;
    }
  }
  return top;
}

/** A whole training run, untraced. Returns the final policy. */
function train(
  means: number[],
  noise: number,
  epsilon: number | null,
  rate: number,
  seed: number,
  iterations: number,
  batch: number,
  epochs: number,
): number[] {
  const learner = new Learner(means, noise, epsilon, rate, new Prng(seed));
  for (let i = 0; i < iterations; i++) {
    const old = softmax(learner.preference);
    const [arms, advantages] = learner.collect(batch);
    for (let e = 0; e < epochs; e++) {
      learner.epoch(arms, advantages, old);
    }
  }
  return softmax(learner.preference);
}

interface Input {
  arms: { name: string; mean: number }[];
  runs: { name: string; epsilon: number | null }[];
  iterations: number;
  batch: number;
  epochs: number;
  noise: number;
  rate: number;
  seed: number;
  trials: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('rejected', 'Outside the clip band');
  const names = input.arms.map((a) => a.name);
  const means = input.arms.map((a) => a.mean);
  const runs = input.runs;
  const iterations = input.iterations;
  const batch = input.batch;
  const epochs = input.epochs;
  let best = 0;
  for (let arm = 0; arm < means.length; arm++) {
    if (means[arm] > means[best]) {
      best = arm;
    }
  }
  const returns = t.plot(
    'return',
    runs.map((r) => r.name),
    'iteration',
    'expected reward',
  );
  returns.reference('best arm', means[best]);
  const epsilon = runs[0].epsilon; // the first run is shown in detail
  const ratios = t.plot('ratio', names, 'iteration', 'new / old probability', { logY: true });
  if (epsilon !== null) {
    ratios.reference('1 + epsilon', 1.0 + epsilon);
    if (epsilon < 1.0) {
      // a ratio cannot fall below 0, so a wider band has no lower edge
      ratios.reference('1 - epsilon', 1.0 - epsilon);
    }
  }
  const table = t.table('batch', names, ['mean', 'pulls', 'advantage', 'old', 'new', 'ratio']);
  for (let arm = 0; arm < names.length; arm++) {
    table.setReal(arm, MEAN, means[arm]);
  }
  const learners = runs.map((r) => new Learner(means, input.noise, r.epsilon, input.rate, new Prng(input.seed)));
  for (let r = 0; r < runs.length; r++) {
    returns.add(runs[r].name, 0, expectedReturn(softmax(learners[r].preference), means));
  }
  for (let iteration = 1; iteration <= iterations; iteration++) {
    t.set('iteration', iteration);
    for (let r = 0; r < runs.length; r++) {
      const learner = learners[r];
      const old = softmax(learner.preference);
      const [arms, advantages] = learner.collect(batch);
      for (let e = 0; e < epochs; e++) {
        learner.epoch(arms, advantages, old);
      }
      const policy = softmax(learner.preference);
      if (r === 0) {
        for (let arm = 0; arm < names.length; arm++) {
          let pulls = 0;
          let total = 0.0;
          for (let i = 0; i < arms.length; i++) {
            if (arms[i] === arm) {
              pulls += 1;
              total += advantages[i];
            }
          }
          const ratio = policy[arm] / old[arm];
          table.set(arm, TAKEN, pulls);
          if (pulls > 0) {
            table.setReal(arm, ADVANTAGE, total / pulls);
          } else {
            table.setText(arm, ADVANTAGE, '-');
          }
          table.setReal(arm, OLD, old[arm]);
          table.setReal(arm, NEW, policy[arm]);
          table.setReal(arm, RATIO, ratio);
          const outside = epsilon !== null && (ratio > 1.0 + epsilon || ratio < 1.0 - epsilon);
          table.mark(arm, RATIO, outside ? 'rejected' : 'idle');
          ratios.add(names[arm], iteration, ratio);
        }
      }
      returns.add(runs[r].name, iteration, expectedReturn(policy, means));
    }
  }
  for (let r = 0; r < runs.length; r++) {
    const policy = softmax(learners[r].preference);
    const top = mostLikely(policy);
    t.note(
      `${runs[r].name}: expected reward ${decimal(expectedReturn(policy, means))} of a possible ` +
        `${decimal(means[best])}; the policy pulls ${names[top]} ${Math.trunc(policy[top] * 100.0 + 0.5)}% of the time`,
    );
  }
  const trials = input.trials;
  const summary: string[] = [];
  for (let r = 0; r < runs.length; r++) {
    let locked = 0;
    let earned = 0.0;
    for (let seed = 1; seed <= trials; seed++) {
      const policy = train(means, input.noise, runs[r].epsilon, input.rate, seed, iterations, batch, epochs);
      const top = mostLikely(policy);
      if (top !== best && policy[top] >= 0.9) {
        locked += 1;
      }
      earned += expectedReturn(policy, means);
    }
    summary.push(`${runs[r].name} ends locked onto a worse arm in ${locked} and earns ${decimal(earned / trials)} on average`);
  }
  t.note(`Trained again with seeds 1 to ${trials}: ${summary.join('; ')}`);
}
