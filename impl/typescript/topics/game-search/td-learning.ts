// TD(0) prediction on a random walk: a walker starts in the middle of a chain and steps left or
// right at random until it falls off an end, earning 1 at the right end and 0 at the left. After
// every step the estimate of the state it left moves towards the reward plus the estimate of the
// state it reached: the target is bootstrapped from the estimates themselves.
import { Prng, type GraphSpec, type TracedGraph, type TracedGrid, type TracedPlot, type Tracer } from '#algoviz';

/** A learning rate as at most two decimals, e.g. 0.1 or 0.05. */
function rateLabel(rate: number): string {
  const hundredths = Math.trunc(rate * 100.0 + 0.5);
  const whole = Math.floor(hundredths / 100);
  const fraction = hundredths % 100;
  if (fraction % 10 === 0) {
    return `${whole}.${Math.floor(fraction / 10)}`;
  }
  return `${whole}.${String(fraction).padStart(2, '0')}`;
}

/**
 * Estimates of every state's value, one set per learning rate, all learning from the same walks.
 *
 * Node 0 of the chain is the left end, nodes 1 to n the states, node n + 1 the right end.
 */
class RandomWalk {
  readonly chain: TracedGraph;
  readonly rates: number[];
  readonly prng: Prng;
  readonly t: Tracer;
  readonly n: number;
  readonly columns: string[];
  readonly table: TracedGrid;
  readonly chart: TracedPlot;
  readonly value: number[][];

  constructor(chain: TracedGraph, rates: number[], prng: Prng, t: Tracer) {
    this.chain = chain;
    this.rates = rates;
    this.prng = prng;
    this.t = t;
    this.n = chain.size() - 2;
    const labels: string[] = [];
    for (let s = 1; s <= this.n; s++) {
      labels.push(chain.label(s));
    }
    this.columns = rates.map((rate) => `α = ${rateLabel(rate)}`);
    this.table = t.table('values', labels, ['true', ...this.columns]);
    this.chart = t.plot('error', this.columns, 'episode', 'mean error');
    // Every estimate starts at 0.5; the ends are worth nothing once reached.
    this.value = rates.map(() => [0.0, ...new Array<number>(this.n).fill(0.5), 0.0]);
    for (let s = 1; s <= this.n; s++) {
      this.table.setReal(s - 1, 0, this.trueValue(s));
      for (let k = 0; k < rates.length; k++) {
        this.table.setReal(s - 1, k + 1, this.value[k][s]);
      }
      chain.setValue(s, this.value[0][s]);
    }
    chain.labelEdge(this.n, this.n + 1, '+1');
  }

  /** The chance of leaving by the right end from state s: s / (n + 1). */
  trueValue(s: number): number {
    return s / (this.n + 1);
  }

  /** The mean distance of the estimates for rate k from the true values. */
  error(k: number): number {
    let total = 0.0;
    for (let s = 1; s <= this.n; s++) {
      total += Math.abs(this.value[k][s] - this.trueValue(s));
    }
    return total / this.n;
  }

  /** Walk from the middle to an end, updating after every step. Returns the steps taken. */
  episode(): number {
    let s = Math.floor((this.n + 1) / 2);
    this.chain.markNode(s, 'active');
    let steps = 0;
    while (s > 0 && s <= this.n) {
      const step = this.prng.nextInt(2);
      const after = step === 0 ? s - 1 : s + 1;
      this.chain.markNode(s, 'idle');
      this.chain.markNode(after, 'active');
      const reward = after === this.n + 1 ? 1.0 : 0.0;
      for (let k = 0; k < this.rates.length; k++) {
        const v = this.value[k];
        const target = reward + v[after]; // bootstrapped: the reward plus the estimate of where the walk went
        const delta = target - v[s];
        this.t.set(`TD error, ${this.columns[k]}`, delta);
        v[s] += this.rates[k] * delta;
        this.table.setReal(s - 1, k + 1, v[s]);
      }
      this.chain.setValue(s, this.value[0][s]);
      s = after;
      steps += 1;
    }
    this.chain.markNode(s, 'idle');
    for (let k = 0; k < this.rates.length; k++) {
      this.t.set(`TD error, ${this.columns[k]}`, null);
    }
    return steps;
  }

  /** Run the episodes. The first `shown` are recorded step by step, the rest only every
   * `every` episodes, by what they changed. */
  learn(episodes: number, shown: number, every: number): void {
    const t = this.t;
    let onScreen = this.value.map((v) => [...v]);
    for (let episode = 1; episode <= episodes; episode++) {
      if (episode <= shown) {
        t.set('episode', episode);
        this.episode();
        this.plotErrors(episode);
        if (episode === 1) {
          this.firstLesson();
        }
        if (episode === shown && shown < episodes) {
          t.note(`From here on the trace skips ahead, showing the estimates every ${every} episodes`);
          onScreen = this.value.map((v) => [...v]);
          t.pause(); // the episodes run on, but their steps are not recorded
        }
      } else {
        this.episode();
        if (episode % every === 0 || episode === episodes) {
          t.resume();
          t.set('episode', episode);
          this.showChanges(onScreen);
          this.plotErrors(episode);
          onScreen = this.value.map((v) => [...v]);
          t.pause();
        }
      }
    }
    t.resume();
  }

  /** After the first episode, say which estimates moved, if only one did. */
  firstLesson(): void {
    const changed: number[] = [];
    for (let s = 1; s <= this.n; s++) {
      if (this.value[0][s] !== 0.5) {
        changed.push(s);
      }
    }
    if (changed.length === 1) {
      this.t.note(
        `Only ${this.chain.label(changed[0])} changed: with every estimate at 0.5 and no reward on the way, ` +
          'the TD error is 0 until the walk reaches an end',
      );
    }
  }

  plotErrors(episode: number): void {
    for (let k = 0; k < this.rates.length; k++) {
      this.chart.add(this.columns[k], episode, this.error(k));
    }
  }

  /** Bring the table and the chain up to date, given the estimates they showed last. */
  showChanges(onScreen: number[][]): void {
    for (let s = 1; s <= this.n; s++) {
      for (let k = 0; k < this.rates.length; k++) {
        if (this.value[k][s] !== onScreen[k][s]) {
          this.table.setReal(s - 1, k + 1, this.value[k][s]);
        }
      }
      if (this.value[0][s] !== onScreen[0][s]) {
        this.chain.setValue(s, this.value[0][s]);
      }
    }
  }
}

interface Input {
  chain: GraphSpec;
  rates: number[];
  seed: number;
  episodes: number;
  shown: number;
  every: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('active', 'Walker');
  const chain = t.graph('chain', input.chain);
  const walk = new RandomWalk(chain, input.rates, new Prng(input.seed), t);
  walk.learn(input.episodes, input.shown, input.every);
}
