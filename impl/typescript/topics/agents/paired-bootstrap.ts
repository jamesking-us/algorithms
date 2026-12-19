// Paired bootstrap: two systems were scored pass or fail on the same eval tasks, and one passed more.
// To see how far that difference could be an accident of which tasks were in the set, draw a new set of
// the same size from the tasks, with replacement, many times, and recompute the difference each time. The
// spread of those differences gives a confidence interval, and the share of resamples in which the first
// system is ahead says how sure the ranking is. The unpaired version draws the tasks separately for each
// system, which throws away the fact that both met the same tasks. The outcomes are illustrative, made by
// a stated rule from the shared Prng.
import { Prng, type TracedArray, type TracedGrid, type Tracer } from '#algoviz';

const BINS = 17; // bars of the histogram
const TASKS = 0; // the columns of the outcomes table
const DRAWN = 1;
const DETAILED = 4; // resamples shown one at a time

/** Illustrative data, not measurements: every task has a difficulty from 0 to 99, and a system
 * passes it when its skill, moved up or down by as much as `luck`, is above the difficulty. Both
 * systems meet the same difficulty, which is what makes their outcomes go together. */
function makeOutcomes(tasks: number, skillA: number, skillB: number, luck: number, prng: Prng): [number[], number[]] {
  const a: number[] = [];
  const b: number[] = [];
  for (let task = 0; task < tasks; task++) {
    const difficulty = prng.nextInt(100);
    const luckA = prng.nextInt(2 * luck + 1) - luck;
    const luckB = prng.nextInt(2 * luck + 1) - luck;
    a.push(skillA + luckA > difficulty ? 1 : 0);
    b.push(skillB + luckB > difficulty ? 1 : 0);
  }
  return [a, b];
}

/** The four numbers the table shows. Paired, the tasks sorted by what the two systems did: both
 * passed, only A, only B, both failed. Unpaired, each system on its own: A passed, A failed, B
 * passed, B failed. */
function countOutcomes(a: number[], b: number[], paired: boolean): number[] {
  const counts = [0, 0, 0, 0];
  for (let i = 0; i < a.length; i++) {
    if (paired) {
      counts[2 * (1 - a[i]) + (1 - b[i])] += 1;
    } else {
      counts[1 - a[i]] += 1;
      counts[3 - b[i]] += 1;
    }
  }
  return counts;
}

/** Draw as many tasks as there are, with replacement, and count the outcomes among the draws, in
 * the order of `countOutcomes`. Paired, both systems are scored on the same draws; unpaired, each
 * gets draws of its own. */
function resample(a: number[], b: number[], paired: boolean, prng: Prng): number[] {
  const n = a.length;
  const drawn = [0, 0, 0, 0];
  for (let k = 0; k < n; k++) {
    const i = prng.nextInt(n);
    if (paired) {
      drawn[2 * (1 - a[i]) + (1 - b[i])] += 1;
    } else {
      const j = prng.nextInt(n);
      drawn[1 - a[i]] += 1;
      drawn[3 - b[j]] += 1;
    }
  }
  return drawn;
}

/** A's passes minus B's. Tasks both passed or both failed cancel, so paired it is "only A" minus
 * "only B". */
function difference(counts: number[], paired: boolean): number {
  return paired ? counts[1] - counts[2] : counts[0] - counts[2];
}

/** The bar a difference falls in: bar 0 starts at `low` and every bar is `width` tasks wide.
 * Differences beyond the ends go in the end bars. */
function binOf(value: number, low: number, width: number): number {
  if (value < low) {
    return 0;
  }
  return Math.min(Math.floor((value - low) / width), BINS - 1);
}

/** Resample `resamples` times. Return the bounds of the middle 95% of the differences, in how many
 * resamples A was ahead, and in how many the two were level. */
function bootstrap(
  a: number[],
  b: number[],
  paired: boolean,
  resamples: number,
  low: number,
  width: number,
  prng: Prng,
  bars: TracedArray,
  outcomes: TracedGrid,
  t: Tracer,
): [number, number, number, number] {
  const n = a.length;
  const tally = new Array<number>(2 * n + 1).fill(0); // tally[d + n] counts the resamples with difference d
  const heights = new Array<number>(BINS).fill(0);
  const batch = Math.max(Math.floor(resamples / 10), 1);
  for (let r = 0; r < resamples; r++) {
    const drawn = resample(a, b, paired, prng);
    const d = difference(drawn, paired);
    tally[d + n] += 1;
    heights[binOf(d, low, width)] += 1;
    if (r < DETAILED) {
      // the first few, in full
      for (let row = 0; row < 4; row++) {
        outcomes.set(row, DRAWN, drawn[row]);
      }
      t.set('difference in this resample', d);
    }
    if (r < DETAILED || (r + 1) % batch === 0 || r + 1 === resamples) {
      t.set('resamples', r + 1);
      for (let k = 0; k < BINS; k++) {
        if (heights[k] !== bars.peek(k)) {
          bars.set(k, heights[k]);
        }
      }
    }
  }
  // The middle 95%: step over the lowest and the highest 2.5% of the sorted differences.
  const skip = Math.floor((resamples * 25) / 1000);
  let lower = -n;
  let below = tally[0];
  while (below <= skip) {
    lower += 1;
    below += tally[lower + n];
  }
  let upper = n;
  let above = tally[2 * n];
  while (above <= skip) {
    upper -= 1;
    above += tally[upper + n];
  }
  let ahead = 0;
  for (let d = 1; d <= n; d++) {
    ahead += tally[d + n];
  }
  return [lower, upper, ahead, tally[n]];
}

interface Input {
  tasks: number;
  paired: boolean;
  resamples: number;
  low: number;
  bin: number;
  seed: number;
  skill_a: number;
  skill_b: number;
  luck: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('active', 'Counts towards the difference');
  t.legend('pivot', 'No difference');
  const n = input.tasks;
  const paired = input.paired;
  const resamples = input.resamples;
  const low = input.low;
  const width = input.bin;
  const prng = new Prng(input.seed);
  const [a, b] = makeOutcomes(n, input.skill_a, input.skill_b, input.luck, prng);
  const rows = paired ? ['both pass', 'only A', 'only B', 'both fail'] : ['A passes', 'A fails', 'B passes', 'B fails'];
  const outcomes = t.table('outcomes', rows, ['tasks', 'drawn']);
  const counts = countOutcomes(a, b, paired);
  for (let row = 0; row < 4; row++) {
    outcomes.set(row, TASKS, counts[row]);
  }
  outcomes.mark(paired ? 1 : 0, TASKS, 'active');
  outcomes.mark(2, TASKS, 'active');
  const observed = difference(counts, paired);
  t.set('observed difference', observed);
  const bars = t.array('differences', new Array<number>(BINS).fill(0));
  bars.mark(binOf(0, low, width), 'pivot');
  t.note(
    `Each bar counts the resamples whose difference falls in a range ${width} ` +
      `${width === 1 ? 'task' : 'tasks'} wide. Bar 0 starts at ${low}, and the marked bar holds a ` +
      'difference of zero',
  );
  const [lower, upper, ahead, level] = bootstrap(a, b, paired, resamples, low, width, prng, bars, outcomes, t);
  bars.range('95%', binOf(lower, low, width), binOf(upper, low, width));
  t.set('interval', `${lower} to ${upper}`);
  t.set('A ahead', ahead);
  const passesA = paired ? counts[0] + counts[1] : counts[0];
  const passesB = paired ? counts[0] + counts[2] : counts[2];
  const verdict =
    lower <= 0 && 0 <= upper
      ? 'the interval includes 0, so this eval cannot tell the two apart'
      : 'the interval excludes 0, so the difference is unlikely to be an accident of the task set';
  t.note(
    `A passes ${passesA} of ${n} tasks and B ${passesB}: ${observed} apart. In ${ahead} of ${resamples} ` +
      `${paired ? 'paired' : 'unpaired'} resamples A is ahead (${level} level), and 95% of the differences lie ` +
      `from ${lower} to ${upper} tasks: ${verdict}`,
  );
}
