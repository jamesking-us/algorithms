// Model routing by cascade: every request goes to a cheap model first, which answers and says how
// confident it is. If the confidence is below a threshold the request escalates to a costly model, and its
// answer is used instead. Sweeping the threshold trades cost against accuracy, and how good the trade is
// depends on whether the cheap model's confidence can be trusted.
import { Prng, type TracedGrid, type TracedPlot, type Tracer } from '#algoviz';

const DIFFICULTY = 0; // the rows of the table of requests
const CONFIDENCE = 1;
const CHEAP_RIGHT = 2;
const COSTLY_RIGHT = 3;
const ESCALATED = 0; // the columns of the sweep
const COST = 1;
const CORRECT = 2;

/** Stand-ins for the two models. The cheap one is right with probability (100 - difficulty) percent;
 * its confidence is 100 - difficulty give or take 10 if it is trustworthy, or a high number that has
 * nothing to do with the difficulty if it is overconfident. The costly one is right costlyAccuracy
 * percent of the time whatever the difficulty. */
function standInModels(difficulties: number[], overconfident: boolean, costlyAccuracy: number, prng: Prng, requests: TracedGrid): void {
  for (let r = 0; r < difficulties.length; r++) {
    const difficulty = difficulties[r];
    const cheapRight = prng.nextInt(100) >= difficulty;
    const noise = prng.nextInt(21);
    let confidence: number;
    if (overconfident) {
      confidence = 75 + noise;
    } else {
      confidence = 100 - difficulty + noise - 10;
    }
    confidence = Math.max(0, Math.min(99, confidence));
    const costlyRight = prng.nextInt(100) < costlyAccuracy;
    requests.set(DIFFICULTY, r, difficulty);
    requests.set(CONFIDENCE, r, confidence);
    requests.set(CHEAP_RIGHT, r, cheapRight ? 1 : 0);
    requests.set(COSTLY_RIGHT, r, costlyRight ? 1 : 0);
  }
}

/** Route every request at one threshold. Return how many escalated, the total cost and the number of
 * correct answers. */
function cascade(requests: TracedGrid, threshold: number, cheapCost: number, costlyCost: number): [number, number, number] {
  let escalated = 0;
  let cost = 0;
  let correct = 0;
  for (let r = 0; r < requests.cols(); r++) {
    cost += cheapCost; // the cheap model always runs
    if (requests.value(CONFIDENCE, r) < threshold) {
      escalated += 1;
      cost += costlyCost;
      correct += requests.value(COSTLY_RIGHT, r);
      requests.mark(CONFIDENCE, r, 'frontier');
    } else {
      correct += requests.value(CHEAP_RIGHT, r);
    }
  }
  return [escalated, cost, correct];
}

/** Run the cascade at each threshold in turn, lowest first, and chart cost against accuracy. */
function sweep(
  requests: TracedGrid,
  thresholds: number[],
  cheapCost: number,
  costlyCost: number,
  table: TracedGrid,
  chart: TracedPlot,
  t: Tracer,
): [number, number, number][] {
  const results: [number, number, number][] = [];
  const n = requests.cols();
  for (const threshold of thresholds) {
    t.set('threshold', threshold);
    const [escalated, cost, correct] = cascade(requests, threshold, cheapCost, costlyCost);
    const row = table.addRow(`below ${threshold}`);
    table.set(row, ESCALATED, escalated);
    table.set(row, COST, cost);
    table.set(row, CORRECT, correct);
    chart.add('cascade', cost, correct / n);
    results.push([escalated, cost, correct]);
  }
  return results;
}

interface Input {
  difficulties: number[];
  overconfident: boolean;
  costly_accuracy: number;
  seed: number;
  thresholds: number[];
  cheap_cost: number;
  costly_cost: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'Escalated');
  t.legend('done', 'Chosen threshold');
  const difficulties = input.difficulties;
  const n = difficulties.length;
  const requests = t.table(
    'requests',
    ['difficulty', 'confidence', 'cheap right', 'costly right'],
    difficulties.map((_, r) => String(r + 1)),
  );
  standInModels(difficulties, input.overconfident, input.costly_accuracy, new Prng(input.seed), requests);
  const table = t.table('sweep', [], ['escalated', 'cost', 'correct']);
  const chart = t.plot('cost against accuracy', ['cascade', 'straight line'], 'total cost (cents)', 'share correct');
  const results = sweep(requests, input.thresholds, input.cheap_cost, input.costly_cost, table, chart, t);
  // The straight line between the two ends is what escalating requests at random would give.
  const first = results[0];
  const last = results[results.length - 1];
  chart.add('straight line', first[1], first[2] / n);
  chart.add('straight line', last[1], last[2] / n);
  let best = 0; // the cheapest threshold whose accuracy is within one answer of the best
  const most = Math.max(...results.map((result) => result[2]));
  while (results[best][2] < most - 1) {
    best += 1;
  }
  table.mark(best, CORRECT, 'done');
  if (best === results.length - 1) {
    t.note(
      `Escalating everything costs ${last[1]} cents for ${last[2]} of ${n} correct. No lower threshold ` +
        'comes within one answer of that: this confidence does not pick out the requests that need ' +
        'the costly model',
    );
  } else {
    t.note(
      `Escalating everything costs ${last[1]} cents for ${last[2]} of ${n} correct. Escalating only below ` +
        `${input.thresholds[best]} costs ${results[best][1]} cents for ${results[best][2]} correct`,
    );
  }
}
