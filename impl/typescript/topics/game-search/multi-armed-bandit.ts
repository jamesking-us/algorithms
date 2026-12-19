// Multi-armed bandits: share pulls between slot machines so as to win often while still finding the best one.
import { Prng, fmath, type TracedGrid, type Tracer } from '#algoviz';

// The columns of the table.
const RATE = 0;
const PULLS = 1;
const WINS = 2;
const ESTIMATE = 3;
const BOUND = 4;

/** The square root by Newton's iteration, written out so that every language computes the same digits.
 * In your own code, call the library's sqrt. */
function squareRoot(value: number): number {
  if (value <= 0.0) {
    return 0.0;
  }
  let root = (value + 1.0) / 2.0; // never below the true root
  for (let i = 0; i < 40; i++) {
    root = (root + value / root) / 2.0;
  }
  return root;
}

/** Arms that pay 1 with a fixed chance each, unknown to the player, and 0 otherwise. */
class Bandit {
  readonly rates: number[];
  readonly strategy: string;
  readonly epsilon: number;
  readonly prng: Prng;
  readonly t: Tracer;
  readonly pulls: number[];
  readonly wins: number[];
  readonly estimate: number[];
  readonly bound: number[];
  total = 0; // pulls so far, over all arms
  readonly table: TracedGrid;

  constructor(rates: number[], strategy: string, epsilon: number, prng: Prng, t: Tracer) {
    this.rates = rates;
    this.strategy = strategy;
    this.epsilon = epsilon;
    this.prng = prng;
    this.t = t;
    this.pulls = new Array<number>(rates.length).fill(0);
    this.wins = new Array<number>(rates.length).fill(0);
    this.estimate = new Array<number>(rates.length).fill(0.0);
    this.bound = new Array<number>(rates.length).fill(0.0);
    const columns = ['true rate', 'pulls', 'wins', 'estimate'];
    if (strategy === 'ucb1') {
      columns.push('bound');
    }
    const labels: string[] = [];
    for (let arm = 0; arm < rates.length; arm++) {
      labels.push(String.fromCharCode(65 + arm));
    }
    this.table = t.table('arms', labels, columns);
    for (let arm = 0; arm < rates.length; arm++) {
      this.table.setReal(arm, RATE, rates[arm]);
    }
  }

  /** The arm with the highest estimate, the first of them if several are equal. */
  bestEstimate(): number {
    let best = 0;
    for (let arm = 1; arm < this.rates.length; arm++) {
      if (this.estimate[arm] > this.estimate[best]) {
        best = arm;
      }
    }
    return best;
  }

  /** Usually the arm that has paid best so far; with chance epsilon, any arm at random. */
  chooseEpsilonGreedy(): number {
    if (this.prng.nextDouble() < this.epsilon) {
      this.t.note('A random arm this time, to explore');
      return this.prng.nextInt(this.rates.length);
    }
    return this.bestEstimate();
  }

  /**
   * Every arm once; then the arm whose estimate plus uncertainty bonus is highest.
   *
   * The bonus sqrt(2 ln n / pulls) is large for an arm that has been tried rarely, and it
   * shrinks as the arm is tried, so no arm is given up on for good.
   */
  chooseUcb1(): number {
    for (let arm = 0; arm < this.rates.length; arm++) {
      if (this.pulls[arm] === 0) {
        return arm;
      }
    }
    let best = 0;
    for (let arm = 0; arm < this.rates.length; arm++) {
      const bonus = squareRoot((2.0 * fmath.log(this.total)) / this.pulls[arm]);
      this.bound[arm] = this.estimate[arm] + bonus;
      this.table.setReal(arm, BOUND, this.bound[arm]);
      if (this.bound[arm] > this.bound[best]) {
        best = arm;
      }
    }
    return best;
  }

  /** Choose an arm, pull it and learn from what it paid. Returns the arm. */
  pull(): number {
    const arm = this.strategy === 'ucb1' ? this.chooseUcb1() : this.chooseEpsilonGreedy();
    this.table.mark(arm, ESTIMATE, 'active');
    const won = this.prng.nextDouble() < this.rates[arm];
    this.total += 1;
    this.pulls[arm] += 1;
    this.table.set(arm, PULLS, this.pulls[arm]);
    if (won) {
      this.wins[arm] += 1;
      this.table.set(arm, WINS, this.wins[arm]);
    }
    this.estimate[arm] = this.wins[arm] / this.pulls[arm];
    this.table.setReal(arm, ESTIMATE, this.estimate[arm]);
    this.table.mark(arm, ESTIMATE, 'idle');
    return arm;
  }

  /** Bring the table up to date, given what it showed last. */
  show(shownPulls: number[], shownWins: number[], shownBound: number[]): void {
    for (let arm = 0; arm < this.rates.length; arm++) {
      if (this.pulls[arm] !== shownPulls[arm]) {
        this.table.set(arm, PULLS, this.pulls[arm]);
        this.table.setReal(arm, ESTIMATE, this.estimate[arm]);
      }
      if (this.wins[arm] !== shownWins[arm]) {
        this.table.set(arm, WINS, this.wins[arm]);
      }
      if (this.strategy === 'ucb1' && this.bound[arm] !== shownBound[arm]) {
        this.table.setReal(arm, BOUND, this.bound[arm]);
      }
    }
  }
}

/**
 * Pull `pulls` times. The first `shown` pulls are shown one by one, then the table is brought up to
 * date after 25, 50, 100 pulls and so on, and the regret is plotted every ten pulls.
 *
 * Regret is what was lost against always pulling the best arm: the best rate minus the rate of
 * the arm pulled, added up. Returns how often each arm was pulled.
 */
function play(rates: number[], strategy: string, epsilon: number, pulls: number, shown: number, seed: number, t: Tracer): number[] {
  const bandit = new Bandit(rates, strategy, epsilon, new Prng(seed), t);
  const chart = t.plot('regret', ['regret'], 'pulls', 'regret');
  let best = 0;
  for (let arm = 1; arm < rates.length; arm++) {
    if (rates[arm] > rates[best]) {
      best = arm;
    }
  }
  let regret = 0.0;
  let nextReport = 25;
  let shownPulls = [...bandit.pulls];
  let shownWins = [...bandit.wins];
  let shownBound = [...bandit.bound];
  if (shown === 0) {
    t.pause();
  }
  for (let n = 1; n <= pulls; n++) {
    const arm = bandit.pull();
    regret += rates[best] - rates[arm];
    if (n <= shown) {
      t.set('pulls', n);
    }
    t.resume(); // if it was paused: what follows is recorded
    if (n % 10 === 0) {
      chart.add('regret', n, regret);
    }
    if (n > shown && (n >= nextReport || n === pulls)) {
      t.set('pulls', n);
      bandit.show(shownPulls, shownWins, shownBound);
      shownPulls = [...bandit.pulls];
      shownWins = [...bandit.wins];
      shownBound = [...bandit.bound];
      while (nextReport <= n) {
        nextReport = 2 * nextReport;
      }
    }
    if (n === shown) {
      t.note('From here on the table is brought up to date after 25, 50, 100 pulls and so on');
      shownPulls = [...bandit.pulls];
      shownWins = [...bandit.wins];
      shownBound = [...bandit.bound];
    }
    if (n >= shown) {
      t.pause(); // the next pull runs, but is not recorded step by step
    }
  }
  t.resume();
  t.note(
    `After ${pulls} pulls the best arm, ${String.fromCharCode(65 + best)}, had ${bandit.pulls[best]} of them. ` +
      `Expected winnings lost to the other arms: ${regretText(regret)}`,
  );
  return bandit.pulls;
}

/** The regret to one decimal place. */
function regretText(regret: number): string {
  const tenths = Math.trunc(regret * 10.0 + 0.5);
  return `${Math.floor(tenths / 10)}.${tenths % 10}`;
}

interface Input {
  arms: number[];
  strategy: string;
  epsilon: number;
  pulls: number;
  shown_pulls: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  play(input.arms, input.strategy, input.epsilon, input.pulls, input.shown_pulls, input.seed, t);
}
