// Parallelization, two ways. Voting: ask the same question several times and keep the most common
// answer, which helps exactly when the right answer is more likely than any single wrong one. Sectioning:
// split a job into independent parts, give each to its own worker, and join the results. The model is a
// stand-in: a noisy answerer that is right with a fixed probability, drawn from the shared generator.
import { Prng, type TracedArray, type TracedList, type TracedPlot, type Tracer } from '#algoviz';

/** The stand-in for one model call: the right answer `truth` p times in 100, otherwise one of the
 * other answers, chosen in proportion to weights (one weight per wrong answer, in order). */
function noisyAnswer(prng: Prng, truth: number, p: number, weights: number[]): number {
  if (prng.nextInt(100) < p) {
    return truth;
  }
  let total = 0;
  for (const weight of weights) {
    total += weight;
  }
  let pick = prng.nextInt(total);
  let k = 0;
  while (pick >= weights[k]) {
    pick -= weights[k];
    k += 1;
  }
  return k < truth ? k : k + 1; // the k-th answer that is not the right one
}

/** The answer given most often. Among equals, the one that was given first. */
function plurality(answers: number[], options: number): number {
  const count = new Array<number>(options).fill(0);
  for (const answer of answers) {
    count[answer] += 1;
  }
  let best = 0;
  for (const c of count) {
    best = Math.max(best, c);
  }
  for (const answer of answers) {
    if (count[answer] === best) {
      return answer;
    }
  }
  return -1; // no answers at all
}

/** Ask the question n times, tally the answers as they arrive, and return the winner. */
function vote(
  tally: TracedArray,
  samples: TracedList<number>,
  prng: Prng,
  n: number,
  truth: number,
  p: number,
  weights: number[],
): number {
  tally.mark(truth, 'target');
  const answers: number[] = [];
  for (let s = 0; s < n; s++) {
    const answer = noisyAnswer(prng, truth, p, weights);
    answers.push(answer);
    samples.append(answer);
    tally.set(answer, tally.peek(answer) + 1);
  }
  const winner = plurality(answers, tally.size());
  tally.mark(winner, winner === truth ? 'done' : 'rejected');
  return winner;
}

/** How many of `trials` separate votes of n answers each come out right. */
function measure(prng: Prng, n: number, trials: number, options: number, truth: number, p: number, weights: number[]): number {
  let right = 0;
  for (let trial = 0; trial < trials; trial++) {
    const answers: number[] = [];
    for (let s = 0; s < n; s++) {
      answers.push(noisyAnswer(prng, truth, p, weights));
    }
    if (plurality(answers, options) === truth) {
      right += 1;
    }
  }
  return right;
}

/** Measure the vote's accuracy for every p in `ps` and every number of votes in `sizes`, and chart
 * it in percent. Return the counts of right outcomes, by p and then by size. */
function accuracyChart(
  chart: TracedPlot,
  prng: Prng,
  sizes: number[],
  trials: number,
  options: number,
  truth: number,
  ps: number[],
  weights: number[],
): number[][] {
  const counts: number[][] = [];
  for (const p of ps) {
    const row: number[] = [];
    for (const n of sizes) {
      const right = measure(prng, n, trials, options, truth, p, weights);
      chart.add(`p = ${p}%`, n, (100.0 * right) / trials);
      row.push(right);
    }
    counts.push(row);
  }
  return counts;
}

/** Sectioning: cut the job into as many runs of neighbouring items as there are result slots, let
 * one worker total each run, and join the totals. A worker's time is the size of its part. Return
 * the joined total and the time taken when the workers run side by side. */
function section(job: TracedArray, results: TracedArray, t: Tracer): [number, number] {
  const n = job.size();
  const workers = results.size();
  let longest = 0;
  for (let w = 0; w < workers; w++) {
    const lo = Math.floor((w * n) / workers);
    const hi = Math.floor(((w + 1) * n) / workers) - 1;
    job.range('part', lo, hi);
    let subtotal = 0;
    for (let i = lo; i <= hi; i++) {
      subtotal += job.get(i);
    }
    results.set(w, subtotal);
    longest = Math.max(longest, subtotal);
  }
  job.range('part', 0, -1);
  let total = 0;
  for (let w = 0; w < workers; w++) {
    // the join
    total += results.get(w);
  }
  t.set('joined result', total);
  t.set('time in parallel', longest);
  return [total, longest];
}

interface Input {
  items?: number[];
  workers: number;
  seed: number;
  options: number;
  truth: number;
  p: number[];
  weights: number[];
  samples: number;
  trials: number;
  sizes: number[];
}

export function run(input: Input, t: Tracer): void {
  if (input.items !== undefined) {
    const job = t.array('job', input.items);
    const results = t.array('results', new Array<number>(input.workers).fill(0));
    const [total, longest] = section(job, results, t);
    t.note(
      `One worker doing every part in turn would take ${total} units of time; ` +
        `${input.workers} side by side take as long as the largest part, ${longest}`,
    );
    return;
  }
  t.legend('target', 'Right answer');
  t.legend('done', 'Winner, right');
  t.legend('rejected', 'Winner, wrong');
  const prng = new Prng(input.seed);
  const options = input.options;
  const truth = input.truth;
  const ps = input.p;
  const weights = input.weights;
  const tally = t.array('tally', new Array<number>(options).fill(0));
  const samples = t.list('answers');
  const winner = vote(tally, samples, prng, input.samples, truth, ps[0], weights);
  t.note(
    `Answer ${truth} is the right one, and ${tally.peek(truth)} of the ${input.samples} answers gave it: ` +
      `the vote picks answer ${winner}, which is ${winner === truth ? 'right' : 'wrong'}`,
  );
  const chart = t.plot(
    'accuracy',
    ps.map((p) => `p = ${p}%`),
    'answers per vote',
    'votes that are right, %',
  );
  t.note(`Now measure: for each size of vote, ${input.trials} separate votes, for each chance p of a single right answer`);
  accuracyChart(chart, prng, input.sizes, input.trials, options, truth, ps, weights);
}
