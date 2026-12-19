// Thompson sampling: run an A/B test by keeping a Beta distribution over each variant's unknown success
// rate, drawing one sample from each, showing the next visitor the variant whose draw is highest, and
// updating that variant's distribution with what the visitor did.
import { Prng, fmath, type PlaneSpec, type TracedArray, type TracedPlane, type Tracer } from '#algoviz';

const STATES = ['target', 'frontier', 'path', 'visited']; // how the curves of variants A, B, C, D are drawn
const SAMPLES = 40; // each curve is drawn through SAMPLES + 1 points

/**
 * A sample from Beta(wins + 1, losses + 1), the belief about a rate after that many wins and losses.
 *
 * A sum of k exponential waits is a Gamma(k) sample, and X / (X + Y) for X ~ Gamma(a) and Y ~ Gamma(b) is
 * a Beta(a, b) sample. An exponential wait is -log of a uniform number. This works for whole-number
 * parameters, which is all a count of wins and losses can give.
 */
function betaDraw(wins: number, losses: number, prng: Prng): number {
  let x = 0.0;
  for (let i = 0; i < wins + 1; i++) {
    x -= fmath.log(1.0 - prng.nextDouble());
  }
  let y = 0.0;
  for (let i = 0; i < losses + 1; i++) {
    y -= fmath.log(1.0 - prng.nextDouble());
  }
  return x / (x + y);
}

/** The density of Beta(wins + 1, losses + 1) at a rate: proportional to rate^wins * (1 - rate)^losses,
 * scaled by (wins + losses + 1)! / (wins! losses!). Computed through logarithms so nothing overflows. */
function betaDensity(wins: number, losses: number, rate: number): number {
  if (rate <= 0.0) {
    return wins === 0 ? losses + 1 : 0.0;
  }
  if (rate >= 1.0) {
    return losses === 0 ? wins + 1 : 0.0;
  }
  let logDensity = fmath.log(wins + losses + 1);
  for (let k = 1; k <= wins; k++) {
    // the binomial coefficient, one factor at a time
    logDensity += fmath.log(losses + k) - fmath.log(k);
  }
  logDensity += wins * fmath.log(rate) + losses * fmath.log(1.0 - rate);
  return fmath.exp(logDensity);
}

/** The belief about one variant as a line across the plane, scaled so that its peak is at height 1. */
function curve(wins: number, losses: number): [number, number][] {
  const heights: number[] = [];
  for (let k = 0; k <= SAMPLES; k++) {
    heights.push(betaDensity(wins, losses, k / SAMPLES));
  }
  let peak = 0.0;
  for (const height of heights) {
    if (height > peak) {
      peak = height;
    }
  }
  const points: [number, number][] = [];
  for (let k = 0; k <= SAMPLES; k++) {
    points.push([k / SAMPLES, heights[k] / peak]);
  }
  return points;
}

function letter(variant: number): string {
  return String.fromCharCode(65 + variant);
}

/** Variants of a page with unknown success rates, and what has been seen of each so far. */
class Experiment {
  readonly rates: number[];
  readonly strategy: string;
  readonly prng: Prng;
  readonly plane: TracedPlane;
  readonly t: Tracer;
  readonly wins: number[];
  readonly losses: number[];
  shown = 0; // visitors so far
  readonly traffic: TracedArray;
  readonly markers: number[] = []; // one point per variant, moved to each draw
  readonly draws: number[]; // the latest draw for each variant
  winner = 0; // the variant whose latest draw was highest

  constructor(rates: number[], strategy: string, prng: Prng, plane: TracedPlane, t: Tracer) {
    this.rates = rates;
    this.strategy = strategy;
    this.prng = prng;
    this.plane = plane;
    this.t = t;
    this.wins = new Array<number>(rates.length).fill(0);
    this.losses = new Array<number>(rates.length).fill(0);
    this.traffic = t.array('traffic', new Array<number>(rates.length).fill(0));
    this.draws = new Array<number>(rates.length).fill(0.5);
    for (let variant = 0; variant < rates.length; variant++) {
      const name = letter(variant);
      t.legend(STATES[variant], `Variant ${name}`);
      this.traffic.pointer(name, variant);
      // The true rate, which the algorithm never sees. Each variant's dot sits a little higher.
      const truth = plane.add(rates[variant], 1.1 + 0.1 * variant, `${name} is really ${percent(rates[variant])}%`);
      plane.mark(truth, STATES[variant]);
      plane.path(name, curve(0, 0), false, STATES[variant]);
      if (strategy === 'thompson') {
        const marker = plane.add(0.5, 0.0, name, 'diamond');
        plane.mark(marker, STATES[variant]);
        this.markers.push(marker);
      }
    }
  }

  /** Thompson sampling draws a rate for every variant from its belief and takes the highest draw.
   * The even split takes the variants in turn. */
  choose(): number {
    if (this.strategy === 'split') {
      return this.shown % this.rates.length;
    }
    this.winner = 0;
    for (let variant = 0; variant < this.rates.length; variant++) {
      this.draws[variant] = betaDraw(this.wins[variant], this.losses[variant], this.prng);
      this.plane.move(this.markers[variant], this.draws[variant], 0.0);
      if (this.draws[variant] > this.draws[this.winner]) {
        this.winner = variant;
      }
    }
    this.plane.probe(this.markers[this.winner]);
    return this.winner;
  }

  /** Choose a variant, show it to one visitor and update the belief about it. Returns the variant. */
  showVisitor(): number {
    const variant = this.choose();
    const converted = this.prng.nextDouble() < this.rates[variant];
    this.shown += 1;
    if (converted) {
      this.wins[variant] += 1;
    } else {
      this.losses[variant] += 1;
    }
    this.traffic.set(variant, this.wins[variant] + this.losses[variant]);
    this.plane.path(letter(variant), curve(this.wins[variant], this.losses[variant]), false, STATES[variant]);
    return variant;
  }

  /** Bring the latest draws, the bars and the curves up to date, given the traffic the bars showed last. */
  redraw(drawn: number[]): void {
    if (this.strategy === 'thompson') {
      for (let variant = 0; variant < this.rates.length; variant++) {
        this.plane.move(this.markers[variant], this.draws[variant], 0.0);
      }
      this.plane.probe(this.markers[this.winner]);
    }
    for (let variant = 0; variant < this.rates.length; variant++) {
      const visitors = this.wins[variant] + this.losses[variant];
      if (visitors !== drawn[variant]) {
        drawn[variant] = visitors;
        this.traffic.set(variant, visitors);
        this.plane.path(letter(variant), curve(this.wins[variant], this.losses[variant]), false, STATES[variant]);
      }
    }
  }
}

/** A rate as a whole number of percent, rounded to the nearest. */
function percent(rate: number): number {
  return Math.trunc(rate * 100.0 + 0.5);
}

/** A non-negative number to one decimal place. */
function onePlace(value: number): string {
  const tenths = Math.trunc(value * 10.0 + 0.5);
  return `${Math.floor(tenths / 10)}.${tenths % 10}`;
}

/** Show the page to `visitors` people. The first few are traced one by one; after that the picture is
 * brought up to date every `reportEvery` visitors. Regret is the conversions lost, in expectation,
 * against showing everyone the best variant. Returns how many visitors each variant got. */
function runTest(
  rates: number[],
  strategy: string,
  visitors: number,
  shownOneByOne: number,
  reportEvery: number,
  seed: number,
  plane: TracedPlane,
  t: Tracer,
): number[] {
  const experiment = new Experiment(rates, strategy, new Prng(seed), plane, t);
  const name = strategy === 'split' ? 'even split' : 'Thompson sampling';
  const chart = t.plot('regret', strategy === 'split' ? ['even split'] : [name, 'even split'], 'visitors', 'conversions lost');
  let best = 0;
  for (let variant = 1; variant < rates.length; variant++) {
    if (rates[variant] > rates[best]) {
      best = variant;
    }
  }
  let regret = 0.0;
  let splitRegret = 0.0; // what taking the variants in turn would have lost by now
  const drawn = new Array<number>(rates.length).fill(0);
  if (shownOneByOne === 0) {
    t.pause();
  }
  for (let visitor = 1; visitor <= visitors; visitor++) {
    if (visitor <= shownOneByOne) {
      t.set('visitor', visitor);
    }
    const variant = experiment.showVisitor();
    regret += rates[best] - rates[variant];
    splitRegret += rates[best] - rates[(visitor - 1) % rates.length];
    t.resume(); // if it was paused: what follows is recorded
    if (visitor === shownOneByOne && visitor < visitors) {
      t.note(`Later visitors are handled the same way. From here on the picture is brought up to date every ${reportEvery} visitors`);
      for (let other = 0; other < rates.length; other++) {
        drawn[other] = experiment.wins[other] + experiment.losses[other];
      }
    }
    if (visitor % reportEvery === 0 || visitor === visitors) {
      if (visitor > shownOneByOne) {
        t.set('visitor', visitor);
        experiment.redraw(drawn);
      }
      chart.add(name, visitor, regret);
      if (strategy !== 'split') {
        chart.add('even split', visitor, splitRegret);
      }
    }
    if (visitor >= shownOneByOne && visitor < visitors) {
      t.pause(); // the next visitor is handled, but not recorded step by step
    }
  }
  const share = percent((experiment.wins[best] + experiment.losses[best]) / visitors);
  t.note(
    `${name}: the best variant, ${letter(best)}, was shown to ${share}% of the ${visitors} ` +
      `visitors. Conversions lost to the other variants, in expectation: ${onePlace(regret)}`,
  );
  const traffic: number[] = [];
  for (let variant = 0; variant < rates.length; variant++) {
    traffic.push(experiment.wins[variant] + experiment.losses[variant]);
  }
  return traffic;
}

interface Input {
  plane: PlaneSpec;
  rates: number[];
  strategy: string;
  visitors: number;
  shown: number;
  report_every: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  const plane = t.plane('beliefs', input.plane);
  runTest(input.rates, input.strategy, input.visitors, input.shown, input.report_every, input.seed, plane, t);
}
