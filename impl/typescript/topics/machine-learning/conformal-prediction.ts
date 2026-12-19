// Split conformal prediction: turning a classifier's scores into sets of classes with a coverage promise.
//
// A calibration set the classifier has not seen gives one number per example: how far the classifier was from
// being sure of the true class. A high quantile of those numbers becomes a threshold, and for a new example
// every class that is not further off than the threshold goes into the prediction set. If the new examples
// are like the calibration ones, the true class is in the set at least as often as was asked for.
//
// The classifier itself is a stand-in: its scores are generated, stronger for the true class, plus noise.
import { Prng, fmath, type TracedGrid, type TracedPlot, type Tracer } from '#algoviz';

const EVERYTHING = 2.0; // a threshold no score can exceed: every class is included

function softmax(logits: number[]): number[] {
  const exps = logits.map((v) => fmath.exp(v));
  let total = 0.0;
  for (const e of exps) {
    total += e;
  }
  return exps.map((e) => e / total);
}

/** One example: its true class, and the probabilities the stand-in classifier gives to each class. */
class Example {
  readonly label: number;
  readonly probabilities: number[];

  constructor(prng: Prng, classes: number, strength: number) {
    this.label = prng.nextInt(classes);
    const logits: number[] = [];
    for (let k = 0; k < classes; k++) {
      const noise = prng.nextGaussian();
      logits.push((k === this.label ? strength : 0.0) + noise);
    }
    this.probabilities = softmax(logits);
  }

  /** The non-conformity score of class k: 1 minus its probability. Small means "fits well". */
  score(k: number): number {
    return 1.0 - this.probabilities[k];
  }
}

/** A sorted copy, smallest first, by insertion sort. */
function inOrder(scores: number[]): number[] {
  const ordered = [...scores];
  for (let a = 1; a < ordered.length; a++) {
    let b = a;
    while (b > 0 && ordered[b] < ordered[b - 1]) {
      [ordered[b], ordered[b - 1]] = [ordered[b - 1], ordered[b]];
      b -= 1;
    }
  }
  return ordered;
}

/** Which of the sorted calibration scores to use: the ⌈(count + 1)·target/100⌉-th smallest.
 *
 * The "+ 1" stands for the new example itself; without it the sets come out slightly too small. */
function rankNeeded(count: number, target: number): number {
  return Math.floor(((count + 1) * target + 99) / 100);
}

function thresholdFrom(ordered: number[], rank: number): number {
  return rank <= ordered.length ? ordered[rank - 1] : EVERYTHING;
}

function hundredths(x: number): number {
  return Math.trunc(x * 100.0 + 0.5);
}

interface Input {
  classes: string[];
  target: number;
  calibration: number;
  test: number;
  runs: number;
  strength: number;
  test_strength: number;
  seed: number;
  shown: number;
  every: number;
}

export function run(input: Input, t: Tracer): void {
  const names = input.classes;
  const classes = names.length;
  const target = input.target;
  const count = input.calibration;
  const tests = input.test;
  const runs = input.runs;
  const shifted = input.test_strength !== input.strength;
  const prng = new Prng(input.seed);
  t.legend('active', 'In the prediction set');
  t.legend('target', 'True class left out');
  t.set('coverage asked for %', target);
  t.set('calibration points', count);

  let table: TracedGrid | null = null;
  let coverage: TracedPlot | null = null;
  let sizes: TracedPlot | null = null;
  let summary: TracedGrid | null = null;
  let lowest = tests; // the fewest and the most test sets that any one run covered
  let highest = 0;
  let coveredOverall = 0;
  for (let attempt = 0; attempt < runs; attempt++) {
    // Calibrate: score every calibration example by its true class, and read off the threshold.
    const scores: number[] = [];
    for (let k = 0; k < count; k++) {
      const example = new Example(prng, classes, input.strength);
      scores.push(example.score(example.label));
    }
    const ordered = inOrder(scores);
    const rank = rankNeeded(count, target);
    const threshold = thresholdFrom(ordered, rank);
    if (attempt === 0) {
      const ranks = t.plot('calibration scores', ['sorted scores', 'threshold'], 'rank', 'calibration score');
      for (let k = 0; k < count; k++) {
        ranks.add('sorted scores', k + 1, ordered[k]);
      }
      t.set('rank needed', rank);
      if (rank <= count) {
        ranks.add('threshold', 1, threshold);
        ranks.add('threshold', count, threshold);
        t.set('threshold', threshold);
        t.note(`The calibration scores in order: the threshold is score number ${rank} of ${count}, so ${rank} of the ${count} fall at or below it`);
      } else {
        t.note(`${count} calibration points are too few for ${target}%: the rank needed, ${rank}, is past the end, so every class has to go into every set`);
      }
      table = t.table('test points', [], [...names, 'set size']);
      coverage = t.plot('coverage', ['covered so far', 'asked for'], 'test points', 'coverage %');
      sizes = t.plot('set size', ['average set size'], 'test points', 'classes per set');
      coverage.add('asked for', 0, target);
      coverage.add('asked for', tests, target);
    }

    // Predict: a class goes into the set when its score is within the threshold.
    let covered = 0;
    let sizeTotal = 0;
    for (let j = 0; j < tests; j++) {
      const example = new Example(prng, classes, input.test_strength);
      let size = 0;
      let holdsTruth = false;
      let row = -1;
      if (attempt === 0 && j < input.shown) {
        row = table!.addRow(`${j + 1} ${names[example.label]}`);
      }
      for (let k = 0; k < classes; k++) {
        const inside = example.score(k) <= threshold;
        if (inside) {
          size += 1;
          if (k === example.label) {
            holdsTruth = true;
          }
        }
        if (row >= 0) {
          table!.set(row, k, hundredths(example.probabilities[k]));
          if (inside) {
            table!.mark(row, k, 'active');
          } else if (k === example.label) {
            table!.mark(row, k, 'target');
          }
        }
      }
      if (row >= 0) {
        table!.set(row, classes, size);
      }
      if (holdsTruth) {
        covered += 1;
      }
      sizeTotal += size;
      if (attempt === 0 && ((j + 1) % input.every === 0 || j + 1 === tests)) {
        coverage!.add('covered so far', j + 1, (covered * 100.0) / (j + 1));
        sizes!.add('average set size', j + 1, sizeTotal / (j + 1));
      }
    }

    if (covered < lowest) {
      lowest = covered;
    }
    if (covered > highest) {
      highest = covered;
    }
    coveredOverall += covered;
    if (attempt === 0) {
      t.set('coverage %', (covered * 100.0) / tests);
      t.set('average set size', sizeTotal / tests);
    }
    if (runs > 1) {
      if (attempt === 0) {
        summary = t.table('runs', [], ['threshold', 'coverage %', 'average set size']);
        t.note(`That was one calibration set. ${runs - 1} more runs follow, each with fresh calibration and test points`);
      }
      const line = summary!.addRow(`run ${attempt + 1}`);
      if (rank <= count) {
        summary!.setReal(line, 0, threshold);
      } else {
        summary!.setText(line, 0, 'none');
      }
      summary!.setReal(line, 1, (covered * 100.0) / tests);
      summary!.setReal(line, 2, sizeTotal / tests);
      if (covered * 100 < target * tests) {
        summary!.mark(line, 1, 'target');
      }
    }
  }

  const total = tests * runs;
  const met = coveredOverall * 100 >= target * total;
  if (runs > 1) {
    t.set('coverage over all runs %', (coveredOverall * 100.0) / total);
    t.note(`Between ${lowest} and ${highest} of each run's ${tests} test sets hold the true class: with ${count} calibration points the threshold is partly luck`);
  }
  if (met && runs > 1) {
    t.note(`Over all the runs ${coveredOverall} of the ${total} test sets hold the true class; ${target}% was asked for. The promise is about this average, not about any one run`);
  } else if (met) {
    t.note(`${coveredOverall} of the ${total} test sets hold the true class; ${target}% was asked for`);
  } else if (shifted) {
    t.note(`The test points are not like the calibration points, so the promise no longer applies: only ${coveredOverall} of the ${total} test sets hold the true class, short of ${target}%`);
  } else {
    t.note(`${coveredOverall} of the ${total} test sets hold the true class, below ${target}%: the promise is an average over calibration sets, and a single test set can fall either side`);
  }
}
