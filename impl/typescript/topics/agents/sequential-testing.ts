// Sequential testing: compare two systems one task at a time with Wald's sequential probability ratio
// test. Only the tasks on which the two disagree carry evidence. Each one moves the log likelihood ratio
// between "B is no better" (B wins half the disagreements) and "B is better by the stated margin" up or
// down by a fixed step, and the test stops as soon as the ratio crosses a boundary set by the two error
// rates. The second mode shows the mistake this replaces: running an ordinary fixed-size test after every
// task and stopping the first time it says "significant". The outcomes are illustrative, made by a stated
// rule from the shared Prng.
import { fmath, Prng, type TracedGrid, type TracedPlot, type Tracer } from '#algoviz';

const ONLY_A = 1; // the rows of the outcomes table: both pass, only A, only B, both fail
const ONLY_B = 2;
const BETTER = 1; // how a test ends
const NO_BETTER = -1;
const UNDECIDED = 0;
const PEEKING = 0; // the rows of the table of experiments
const ONCE = 1;
const SEQUENTIAL = 2;
const FIXED_CAP = 600; // the largest fixed-size test searched for

/** Illustrative data, not measurements: the task has a difficulty from 0 to 99, and a system passes
 * it when its skill, moved up or down by as much as `luck`, is above the difficulty. */
function runTask(skillA: number, skillB: number, luck: number, prng: Prng): [number, number] {
  const difficulty = prng.nextInt(100);
  const luckA = prng.nextInt(2 * luck + 1) - luck;
  const luckB = prng.nextInt(2 * luck + 1) - luck;
  return [skillA + luckA > difficulty ? 1 : 0, skillB + luckB > difficulty ? 1 : 0];
}

/** The chance of k or more successes in n tries that each succeed with chance p: the sum of the
 * binomial terms from n down to k, each made from the one above it. */
function upperTail(n: number, k: number, p: number): number {
  let term = 1.0;
  for (let i = 0; i < n; i++) {
    term *= p; // p^n, the chance that every try succeeds
  }
  let total = 0.0;
  for (let j = n; j > k - 1; j--) {
    total += term;
    term = (((term * j) / (n - j + 1)) * (1.0 - p)) / p;
  }
  return total;
}

/** The smallest number of disagreements at which a test planned in advance has the same two error
 * rates: it calls B better when B wins at least c of n, with c the smallest count that chance alone
 * reaches with probability at most alpha, and it must then catch a real margin with probability at
 * least 1 - beta. Returns 0 if none up to FIXED_CAP does. */
function fixedSize(p1: number, alpha: number, beta: number): number {
  for (let n = 1; n <= FIXED_CAP; n++) {
    // Walk c down from n while the chance of c or more wins by luck stays within alpha.
    let nullTerm = 1.0;
    let realTerm = 1.0;
    for (let i = 0; i < n; i++) {
      nullTerm *= 0.5;
      realTerm *= p1;
    }
    let nullTail = 0.0;
    let power = 0.0;
    let c = n;
    while (c >= 0 && nullTail + nullTerm <= alpha) {
      nullTail += nullTerm;
      power += realTerm;
      nullTerm = (nullTerm * c) / (n - c + 1);
      realTerm = (((realTerm * c) / (n - c + 1)) * (1.0 - p1)) / p1;
      c -= 1;
    }
    if (power >= 1.0 - beta) {
      return n;
    }
  }
  return 0;
}

/** Wald's test between "B wins half the disagreements" and "B wins p1 of them". */
class Sprt {
  readonly win: number; // what a disagreement B wins adds to the ratio
  readonly loss: number; // what one A wins adds: a negative number
  readonly accept: number; // at or above this: B is better
  readonly reject: number; // at or below this: B is no better
  ratio = 0.0;

  constructor(p1: number, alpha: number, beta: number) {
    this.win = fmath.log(p1 / 0.5);
    this.loss = fmath.log((1.0 - p1) / 0.5);
    this.accept = fmath.log((1.0 - beta) / alpha);
    this.reject = fmath.log(beta / (1.0 - alpha));
  }

  /** Take in one task and say whether the test has ended. */
  update(a: number, b: number): number {
    if (b > a) {
      this.ratio += this.win;
    } else if (a > b) {
      this.ratio += this.loss;
    }
    if (this.ratio >= this.accept) {
      return BETTER;
    }
    if (this.ratio <= this.reject) {
      return NO_BETTER;
    }
    return UNDECIDED;
  }
}

/** A probability to three decimal places, written the same way in every language. */
function thousandths(value: number): string {
  const shown = Math.trunc(value * 1000.0 + 0.5);
  let digits = String(shown % 1000);
  while (digits.length < 3) {
    digits = '0' + digits;
  }
  return String(Math.floor(shown / 1000)) + '.' + digits;
}

/** Run tasks until the ratio crosses a boundary or the limit is reached. Return the verdict, the
 * tasks used, and how many disagreements went to A and to B. */
function sequentialTest(
  sprt: Sprt,
  limit: number,
  skillA: number,
  skillB: number,
  luck: number,
  prng: Prng,
  outcomes: TracedGrid,
  chart: TracedPlot,
): [number, number, number, number] {
  const counts = [0, 0, 0, 0];
  let verdict = UNDECIDED;
  let tasks = 0;
  while (tasks < limit && verdict === UNDECIDED) {
    const [a, b] = runTask(skillA, skillB, luck, prng);
    tasks += 1;
    const row = 2 * (1 - a) + (1 - b);
    counts[row] += 1;
    outcomes.set(row, 0, counts[row]);
    verdict = sprt.update(a, b);
    chart.add('evidence', tasks, sprt.ratio);
  }
  return [verdict, tasks, counts[ONLY_A], counts[ONLY_B]];
}

interface Input {
  mode: string;
  alpha: number;
  beta: number;
  margin: number;
  limit: number;
  experiments: number;
  skill_a: number;
  skill_b: number;
  luck: number;
  seed: number;
}

function showSequential(input: Input, t: Tracer): void {
  t.legend('active', 'A disagreement: counts as evidence');
  const alpha = input.alpha / 100.0;
  const beta = input.beta / 100.0;
  const p1 = input.margin / 100.0;
  const limit = input.limit;
  const sprt = new Sprt(p1, alpha, beta);
  const outcomes = t.table('outcomes', ['both pass', 'only A', 'only B', 'both fail'], ['tasks']);
  outcomes.mark(ONLY_A, 0, 'active');
  outcomes.mark(ONLY_B, 0, 'active');
  const chart = t.plot('log likelihood ratio', ['evidence', 'B is better', 'B is no better'], 'task', 'log likelihood ratio');
  chart.add('B is better', 0, sprt.accept);
  chart.add('B is better', limit, sprt.accept);
  chart.add('B is no better', 0, sprt.reject);
  chart.add('B is no better', limit, sprt.reject);
  chart.add('evidence', 0, 0.0);
  const planned = fixedSize(p1, alpha, beta);
  t.set('a fixed-size test needs (disagreements)', planned > 0 ? planned : `more than ${FIXED_CAP}`);
  t.note(
    'Each task only B passes moves the evidence up, each task only A passes moves it down further, and ' +
      'a task both pass or both fail leaves it where it is. The test stops at the first line it reaches',
  );
  const [verdict, tasks, winsA, winsB] = sequentialTest(
    sprt,
    limit,
    input.skill_a,
    input.skill_b,
    input.luck,
    new Prng(input.seed),
    outcomes,
    chart,
  );
  t.set('tasks used', tasks);
  t.set('disagreements used', winsA + winsB);
  const split = `${winsB} of the ${winsA + winsB} disagreements went to B`;
  if (verdict === BETTER) {
    t.set('verdict', 'B is better');
    t.note(`After ${tasks} tasks ${split} and the evidence crosses the upper line: stop and call B better`);
  } else if (verdict === NO_BETTER) {
    t.set('verdict', 'B is no better');
    t.note(`After ${tasks} tasks ${split} and the evidence crosses the lower line: stop and call B no better`);
  } else {
    t.set('verdict', 'undecided');
    t.note(
      `The limit of ${limit} tasks is reached with the evidence still between the lines: ${split}, too ` +
        'close to either claim to settle it',
    );
  }
}

/** One experiment of `limit` tasks, read three ways. Return the task at which a peeker stops (0 if
 * never), whether one test at the end calls B better, whether the sequential test does, and the
 * p-value at the end. With a chart, the p-value is drawn after every disagreement. */
function oneExperiment(
  limit: number,
  skillA: number,
  skillB: number,
  luck: number,
  p1: number,
  alpha: number,
  beta: number,
  prng: Prng,
  chart: TracedPlot | null,
): [number, boolean, boolean, number] {
  const sprt = new Sprt(p1, alpha, beta);
  let sequential = UNDECIDED;
  let winsA = 0;
  let winsB = 0;
  let stoppedAt = 0;
  let pValue = 1.0;
  for (let task = 1; task <= limit; task++) {
    const [a, b] = runTask(skillA, skillB, luck, prng);
    if (sequential === UNDECIDED) {
      sequential = sprt.update(a, b);
    }
    if (a === b) {
      continue;
    }
    if (b > a) {
      winsB += 1;
    } else {
      winsA += 1;
    }
    // The ordinary test: how often would chance alone give B this many of the disagreements?
    pValue = upperTail(winsA + winsB, winsB, 0.5);
    if (chart !== null) {
      chart.add('p-value', task, pValue);
    }
    if (stoppedAt === 0 && pValue < alpha) {
      stoppedAt = task;
    }
  }
  return [stoppedAt, pValue < alpha, sequential === BETTER, pValue];
}

function showPeeking(input: Input, t: Tracer): void {
  const alpha = input.alpha / 100.0;
  const beta = input.beta / 100.0;
  const p1 = input.margin / 100.0;
  const limit = input.limit;
  const experiments = input.experiments;
  const skillA = input.skill_a;
  const skillB = input.skill_b;
  const luck = input.luck;
  const prng = new Prng(input.seed);
  const first = t.plot('p-value in experiment 1', ['p-value', 'threshold'], 'task', 'p-value');
  first.add('threshold', 0, alpha);
  first.add('threshold', limit, alpha);
  const declared = t.table(
    'experiments that call B better',
    ['peek after every task', 'one test at the end', 'sequential test'],
    ['count', 'percent'],
  );
  const rate = t.plot('called better (percent of experiments)', ['peeking', 'one test', 'sequential'], 'experiments', 'percent');
  const counts = [0, 0, 0];
  const shown = [-1, -1, -1];
  const batch = Math.max(Math.floor(experiments / 15), 1);
  for (let e = 1; e <= experiments; e++) {
    const [stoppedAt, once, sequential, pValue] = oneExperiment(
      limit,
      skillA,
      skillB,
      luck,
      p1,
      alpha,
      beta,
      prng,
      e === 1 ? first : null,
    );
    if (e === 1 && stoppedAt > 0) {
      t.note(
        `Experiment 1: after task ${stoppedAt} the p-value is below ${thousandths(alpha)}. Someone who ` +
          'checks after every task stops here and reports that B is better. Left to run, the same ' +
          `experiment ends with p = ${thousandths(pValue)}`,
      );
    } else if (e === 1) {
      t.note(
        `Experiment 1: the p-value never drops below ${thousandths(alpha)}, so checking after every ` +
          `task changes nothing this time. It ends with p = ${thousandths(pValue)}`,
      );
    }
    if (stoppedAt > 0) {
      counts[PEEKING] += 1;
    }
    if (once) {
      counts[ONCE] += 1;
    }
    if (sequential) {
      counts[SEQUENTIAL] += 1;
    }
    if (e === 1 || e % batch === 0 || e === experiments) {
      t.set('experiments', e);
      for (let row = 0; row < 3; row++) {
        if (counts[row] !== shown[row]) {
          declared.set(row, 0, counts[row]);
          shown[row] = counts[row];
        }
      }
      rate.add('peeking', e, (100.0 * counts[PEEKING]) / e);
      rate.add('one test', e, (100.0 * counts[ONCE]) / e);
      rate.add('sequential', e, (100.0 * counts[SEQUENTIAL]) / e);
    }
  }
  for (let row = 0; row < 3; row++) {
    declared.set(row, 1, Math.floor((200 * counts[row] + experiments) / (2 * experiments)));
  }
  const same = skillA === skillB;
  t.note(
    `Of ${experiments} experiments, checking after every task calls B better in ${counts[PEEKING]}, one test ` +
      `at the end in ${counts[ONCE]} and the sequential test in ${counts[SEQUENTIAL]}. ` +
      (same
        ? 'The two systems are the same, so every one of those is a false alarm'
        : 'The two systems really differ here, so these are not all false alarms'),
  );
}

export function run(input: Input, t: Tracer): void {
  if (input.mode === 'peeking') {
    showPeeking(input, t);
  } else {
    showSequential(input, t);
  }
}
