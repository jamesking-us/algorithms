// ROC curves, AUC and precision-recall: how good is a classifier's score at putting positives above negatives?
//
// Every example has a score and a true class. A threshold turns scores into answers: at or above it, "positive".
// Lowering the threshold from the top score to the bottom one lets the examples in one at a time, and each step
// moves the true positive rate (the share of positives let in) or the false positive rate (the share of negatives
// let in). The ROC curve plots one against the other; the area under it (AUC) is computed by the trapezoid rule and
// checked against its other meaning: the share of positive-negative pairs that the scores put in the right order.
import { Prng, type PlaneSpec, type Tracer } from '#algoviz';

/** Scores from 0 to 100, scattered around a mean, rounded to a multiple of `step`. A stand-in classifier. */
function makeScores(prng: Prng, count: number, mean: number, spread: number, step: number): number[] {
  const scores: number[] = [];
  for (let k = 0; k < count; k++) {
    let value = mean + spread * prng.nextGaussian();
    value = value < 0.0 ? 0.0 : value > 100.0 ? 100.0 : value;
    const whole = Math.trunc(value + 0.5);
    scores.push(Math.floor((whole + Math.floor(step / 2)) / step) * step);
  }
  return scores;
}

/** The examples from the highest score to the lowest; on a tie positives first, then by number. */
function ranked(scores: number[], positive: boolean[]): number[] {
  const order = scores.map((_, k) => k);
  order.sort((a, b) => scores[b] - scores[a] || (positive[a] ? 0 : 1) - (positive[b] ? 0 : 1) || a - b);
  return order;
}

/** The other meaning of AUC: the share of (positive, negative) pairs where the positive scores higher, a tie
 * counting one half. Every pair is compared. */
function pairAuc(scores: number[], positive: boolean[]): number {
  let halves = 0;
  let pairs = 0;
  for (let p = 0; p < scores.length; p++) {
    if (!positive[p]) {
      continue;
    }
    for (let n = 0; n < scores.length; n++) {
      if (positive[n]) {
        continue;
      }
      pairs += 1;
      if (scores[p] > scores[n]) {
        halves += 2;
      } else if (scores[p] === scores[n]) {
        halves += 1;
      }
    }
  }
  return halves / (2.0 * pairs);
}

interface Input {
  seed: number;
  step: number;
  positives: number;
  negatives: number;
  positive_mean: number;
  negative_mean: number;
  spread: number;
  plane: PlaneSpec;
}

export function run(input: Input, t: Tracer): void {
  const prng = new Prng(input.seed);
  const step = input.step;
  const scores = makeScores(prng, input.positives, input.positive_mean, input.spread, step);
  scores.push(...makeScores(prng, input.negatives, input.negative_mean, input.spread, step));
  const positive = scores.map((_, k) => k < input.positives);
  const totalPositive = input.positives;
  const totalNegative = input.negatives;
  t.legend('done', 'True positive (let in)');
  t.legend('rejected', 'False positive (let in)');

  const order = ranked(scores, positive);
  const bars = t.labelledArray(
    'scores',
    order.map((k) => scores[k]),
    order.map((k) => (positive[k] ? '+' : '-')),
  );
  const roc = t.plane('ROC curve', input.plane);
  roc.path(
    'chance',
    [
      [0.0, 0.0],
      [1.0, 1.0],
    ],
    false,
    'visited',
  );
  roc.path('ROC', [[0.0, 0.0]], false, 'path');
  const curve: [number, number][] = [[0.0, 0.0]];
  const chart = t.plot('precision-recall', ['precision'], 'recall', 'precision', { yRange: [0, 1] });
  chart.reference('share of positives', totalPositive / (totalPositive + totalNegative));

  let truePositives = 0;
  let falsePositives = 0;
  let area = 0.0;
  let i = 0;
  while (i < order.length) {
    const threshold = scores[order[i]];
    t.set('threshold', threshold);
    // Everything scoring at least the threshold is let in together: tied examples move as one.
    while (i < order.length && scores[order[i]] === threshold) {
      if (positive[order[i]]) {
        truePositives += 1;
        bars.mark(i, 'done');
      } else {
        falsePositives += 1;
        bars.mark(i, 'rejected');
      }
      i += 1;
    }
    bars.pointer('threshold', i - 1);
    t.set('true positives', truePositives);
    t.set('false positives', falsePositives);
    const x = falsePositives / totalNegative;
    const y = truePositives / totalPositive;
    const previous = curve[curve.length - 1];
    area += ((x - previous[0]) * (y + previous[1])) / 2.0;
    curve.push([x, y]);
    roc.extend('ROC', x, y);
    chart.add('precision', truePositives / totalPositive, truePositives / (truePositives + falsePositives));
  }

  roc.path('area', [...curve, [1.0, 0.0]], true, 'path', true);
  t.set('AUC by trapezoids', area);
  const pairs = pairAuc(scores, positive);
  t.set('AUC by pairs', pairs);
  t.note(`The area under the curve is the share of positive-negative pairs the scores put in order, a tie counting half: ${totalPositive * totalNegative} pairs, the same number both ways`);
  if (totalNegative >= 4 * totalPositive) {
    t.note(`With ${totalNegative} negatives to ${totalPositive} positives a small false positive rate is still many false positives: the ROC curve looks good while precision falls towards the share of positives`);
  } else if (area < 0.6) {
    t.note('The curve hugs the diagonal: the scores barely separate the classes, and the area is near one half');
  }
}
