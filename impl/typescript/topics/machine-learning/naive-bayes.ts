// Naive Bayes: classify by counting how often each feature value occurs with each class, then multiplying.
import { fmath, type TracedGrid, type Tracer } from '#algoviz';

/** Where the counts live. Row 0 of the table counts the examples of each class;
 * feature f's value v has the row `firstRow[f] + v`, counting the examples of each class that had it. */
interface Layout {
  firstRow: number[];
  choices: number[]; // how many different values each feature can take
  smoothing: number; // added to every count, so that nothing unseen is impossible
}

/** Training is only counting: add one example to the table. */
function learn(counts: TracedGrid, layout: Layout, example: number[], label: number): void {
  counts.set(0, label, counts.value(0, label) + 1);
  for (let f = 0; f < example.length; f++) {
    const row = layout.firstRow[f] + example[f];
    counts.set(row, label, counts.value(row, label) + 1);
  }
}

/**
 * log P(class) plus log P(value | class) for each of the query's values. null if one of them is zero.
 *
 * Adding logarithms is multiplying probabilities, without the product shrinking until it underflows.
 */
function logScore(counts: TracedGrid, t: Tracer, layout: Layout, query: number[], c: number, name: string): number | null {
  let examples = 0;
  for (let k = 0; k < counts.cols(); k++) {
    examples += counts.value(0, k);
  }
  const inClass = counts.get(0, c);
  if (inClass === 0) {
    return null;
  }
  let score = fmath.log(inClass / examples); // the prior: how common the class is
  t.set(name, score);
  for (let f = 0; f < query.length; f++) {
    const seen = counts.get(layout.firstRow[f] + query[f], c);
    if (seen + layout.smoothing === 0) {
      return null;
    }
    const likelihood = (seen + layout.smoothing) / (inClass + layout.smoothing * layout.choices[f]);
    t.set('likelihood', likelihood);
    score += fmath.log(likelihood);
    t.set(name, score);
  }
  return score;
}

/** Turn log scores into probabilities that add up to 1. All zero if every class was ruled out. */
function probabilities(scores: (number | null)[]): number[] {
  let top: number | null = null;
  for (const score of scores) {
    if (score !== null && (top === null || score > top)) {
      top = score;
    }
  }
  // Subtracting the largest score first keeps exp away from underflow; the ratios do not change.
  const weights = scores.map((score) => (score === null || top === null ? 0.0 : fmath.exp(score - top)));
  let total = 0.0;
  for (const weight of weights) {
    total += weight;
  }
  return weights.map((weight) => (total > 0.0 ? weight / total : 0.0));
}

/** The class with the highest score, the earlier of two equal ones, or -1 if every class is ruled out. */
function classify(counts: TracedGrid, t: Tracer, layout: Layout, query: number[], classes: string[]): number {
  const scores: (number | null)[] = [];
  let best = -1;
  for (let c = 0; c < classes.length; c++) {
    const score = logScore(counts, t, layout, query, c, 'log score for ' + classes[c]);
    if (score === null) {
      t.set('log score for ' + classes[c], 'ruled out by a zero');
    } else if (best < 0 || score > scores[best]!) {
      best = c;
    }
    scores.push(score);
  }
  const shares = probabilities(scores);
  for (let c = 0; c < classes.length; c++) {
    t.set('P(' + classes[c] + ')', shares[c]);
  }
  return best;
}

interface Input {
  classes: string[];
  features: { values: string[] }[];
  smoothing: number;
  examples: string[][];
  queries: string[][];
}

export function run(input: Input, t: Tracer): void {
  const classes = input.classes;
  const features = input.features;
  const rowLabels = ['all'];
  const layout: Layout = { firstRow: [], choices: [], smoothing: input.smoothing };
  for (const feature of features) {
    layout.firstRow.push(rowLabels.length);
    layout.choices.push(feature.values.length);
    rowLabels.push(...feature.values);
  }
  const counts = t.table('counts', rowLabels, classes);
  t.set('smoothing', layout.smoothing);

  t.note('Count the examples: how often does each value occur with each class?');
  for (let i = 0; i < input.examples.length; i++) {
    const words = input.examples[i];
    const example = features.map((feature, f) => feature.values.indexOf(words[f]));
    const label = classes.indexOf(words[features.length]);
    t.note('Example ' + String(i + 1) + ' (' + classes[label] + '): ' + words.slice(0, features.length).join(', '));
    learn(counts, layout, example, label);
  }
  // Write down the combinations that never occurred: the zeros are what smoothing is for.
  for (let row = 0; row < counts.rows(); row++) {
    for (let c = 0; c < classes.length; c++) {
      if (counts.value(row, c) === 0) {
        counts.set(row, c, 0);
      }
    }
  }

  let answered = -1;
  for (const q of input.queries) {
    const query = features.map((feature, f) => feature.values.indexOf(q[f]));
    if (answered >= 0) {
      counts.mark(0, answered, 'idle');
    }
    t.note('Classify: ' + q.join(', '));
    answered = classify(counts, t, layout, query, classes);
    t.set('answer', answered >= 0 ? classes[answered] : 'none');
    if (answered >= 0) {
      counts.mark(0, answered, 'done');
    }
  }
}
