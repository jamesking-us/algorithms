// Calibration: does a classifier that says "90% sure" turn out right 90% of the time?
//
// The predictions are sorted into bins by confidence, and each bin's mean confidence is compared with the
// share of its predictions that were right: the reliability diagram. The expected calibration error (ECE)
// is the average gap. Temperature scaling then divides every score by one number T, chosen to minimise the
// negative log-likelihood, and the diagram is drawn again. The predictions are made up by a stated rule.
import { Prng, fmath, type PlaneSpec, type TracedGrid, type TracedPlane, type TracedPlot, type Tracer } from '#algoviz';

const GOLDEN = 0.6180339887498949; // (sqrt(5) - 1) / 2

interface Rule {
  kind: string;
  factor?: number;
  pivot?: number;
}

/** The stand-in classifier. Each prediction has a true margin m: it is right with probability sigmoid(m).
 *
 * What the classifier reports is a distorted score: m times a factor ("scale"), or m * m / pivot ("twist"),
 * which is too small below the pivot and too large above it. */
function makePredictions(prng: Prng, count: number, maxMargin: number, rule: Rule): [number[], boolean[]] {
  const scores: number[] = [];
  const right: boolean[] = [];
  for (let k = 0; k < count; k++) {
    const margin = maxMargin * prng.nextDouble();
    const chance = prng.nextDouble();
    right.push(chance < fmath.sigmoid(margin));
    if (rule.kind === 'scale') {
      scores.push(margin * rule.factor!);
    } else {
      scores.push((margin * margin) / rule.pivot!);
    }
  }
  return [scores, right];
}

/** log(sigmoid(x)), arranged so that neither tail overflows. */
function logSigmoid(x: number): number {
  if (x >= 0.0) {
    return -fmath.log(1.0 + fmath.exp(-x));
  }
  return x - fmath.log(1.0 + fmath.exp(x));
}

/** The mean of -log(probability given to what actually happened), with every score divided by T. */
function negativeLogLikelihood(scores: number[], right: boolean[], temperature: number): number {
  let total = 0.0;
  for (let k = 0; k < scores.length; k++) {
    const scaled = scores[k] / temperature;
    total -= right[k] ? logSigmoid(scaled) : logSigmoid(-scaled);
  }
  return total / scores.length;
}

/** Predictions grouped by confidence, in equal slices of the range from 0.5 to 1. */
class Bins {
  readonly count: number[];
  readonly confidence: number[]; // the sum of the confidences in the bin
  readonly right: number[];
  readonly total: number;

  constructor(scores: number[], right: boolean[], temperature: number, count: number) {
    this.count = new Array<number>(count).fill(0);
    this.confidence = new Array<number>(count).fill(0.0);
    this.right = new Array<number>(count).fill(0);
    this.total = scores.length;
    for (let k = 0; k < scores.length; k++) {
      const confidence = fmath.sigmoid(scores[k] / temperature);
      const b = Math.min(count - 1, Math.trunc((confidence - 0.5) * 2.0 * count));
      this.count[b] += 1;
      this.confidence[b] += confidence;
      if (right[k]) {
        this.right[b] += 1;
      }
    }
  }

  meanConfidence(b: number): number {
    return this.confidence[b] / this.count[b];
  }

  accuracy(b: number): number {
    return this.right[b] / this.count[b];
  }

  /** The gap between confidence and accuracy in each bin, weighted by the share of predictions in it. */
  expectedCalibrationError(): number {
    let total = 0.0;
    for (let b = 0; b < this.count.length; b++) {
      if (this.count[b] > 0) {
        const gap = this.accuracy(b) - this.meanConfidence(b);
        total += this.count[b] * (gap >= 0.0 ? gap : -gap);
      }
    }
    return total / this.total;
  }
}

/** A share between 0 and 1 as a whole percentage. */
function percent(x: number): number {
  return Math.trunc(x * 100.0 + 0.5);
}

/** Fill the table and draw one point per bin on the reliability diagram, joined by a line. */
function show(bins: Bins, table: TracedGrid, diagram: TracedPlane, name: string, state: string): number[] {
  const points: number[] = [];
  const line: [number, number][] = [];
  for (let b = 0; b < bins.count.length; b++) {
    table.set(b, 0, bins.count[b]);
    if (bins.count[b] === 0) {
      for (let column = 1; column < 4; column++) {
        table.setText(b, column, '-');
      }
      continue;
    }
    const confidence = bins.meanConfidence(b);
    const accuracy = bins.accuracy(b);
    table.set(b, 1, percent(confidence));
    table.set(b, 2, percent(accuracy));
    table.set(b, 3, percent(accuracy) - percent(confidence));
    points.push(diagram.add(confidence, accuracy, null, 'diamond'));
    line.push([confidence, accuracy]);
  }
  diagram.path(name, line, false, state);
  return points;
}

/** Scan a grid of temperatures for the lowest loss, then close in on the minimum by golden-section search.
 *
 * The loss is convex in 1 / T, so it has a single valley in T and narrowing a bracket around it is safe. */
function fitTemperature(scores: number[], right: boolean[], low: number, high: number, steps: number, chart: TracedPlot): number {
  const width = (high - low) / (steps - 1);
  let best = low;
  let bestLoss = 0.0;
  for (let k = 0; k < steps; k++) {
    const temperature = low + width * k;
    const loss = negativeLogLikelihood(scores, right, temperature);
    chart.add('loss', temperature, loss);
    if (k === 0 || loss < bestLoss) {
      best = temperature;
      bestLoss = loss;
    }
  }
  let a = Math.max(low, best - width);
  let b = Math.min(high, best + width);
  let left = b - GOLDEN * (b - a);
  let rightSide = a + GOLDEN * (b - a);
  let leftLoss = negativeLogLikelihood(scores, right, left);
  let rightLoss = negativeLogLikelihood(scores, right, rightSide);
  while (b - a > 1e-4) {
    if (leftLoss < rightLoss) {
      b = rightSide;
      rightSide = left;
      rightLoss = leftLoss;
      left = b - GOLDEN * (b - a);
      leftLoss = negativeLogLikelihood(scores, right, left);
    } else {
      a = left;
      left = rightSide;
      leftLoss = rightLoss;
      rightSide = a + GOLDEN * (b - a);
      rightLoss = negativeLogLikelihood(scores, right, rightSide);
    }
  }
  return (a + b) / 2.0;
}

interface Input {
  seed: number;
  count: number;
  max_margin: number;
  rule: Rule;
  bins: number;
  plane: PlaneSpec;
  search: { low: number; high: number; steps: number };
}

export function run(input: Input, t: Tracer): void {
  const prng = new Prng(input.seed);
  const [scores, right] = makePredictions(prng, input.count, input.max_margin, input.rule);
  const count = input.bins;
  const labels: string[] = [];
  for (let b = 0; b < count; b++) {
    labels.push(`${50 + Math.floor((50 * b) / count)}-${50 + Math.floor((50 * (b + 1)) / count)}%`);
  }
  t.legend('target', 'Before scaling');
  t.legend('done', 'After scaling');

  const diagram = t.plane('reliability', input.plane);
  diagram.path('perfect calibration', [
    [0.5, 0.5],
    [1.0, 1.0],
  ]);
  const table = t.table('bins', labels, ['count', 'confidence %', 'accuracy %', 'gap']);
  const before = new Bins(scores, right, 1.0, count);
  const points = show(before, table, diagram, 'before', 'target');
  const errorBefore = before.expectedCalibrationError();
  t.set('ECE before', errorBefore);
  t.set('loss before', negativeLogLikelihood(scores, right, 1.0));

  const chart = t.plot('loss', ['loss'], 'temperature', 'negative log-likelihood');
  const search = input.search;
  const temperature = fitTemperature(scores, right, search.low, search.high, search.steps, chart);
  t.set('temperature', temperature);
  t.set('loss after', negativeLogLikelihood(scores, right, temperature));
  if (0.95 < temperature && temperature < 1.05) {
    t.note('The best temperature is almost exactly 1: dividing by it changes almost nothing');
  } else if (temperature > 1.0) {
    t.note('The best temperature is above 1: dividing by it pulls every confidence towards 50%');
  } else {
    t.note('The best temperature is below 1: dividing by it pushes every confidence away from 50%');
  }

  diagram.removeAll(points);
  const after = new Bins(scores, right, temperature, count);
  show(after, table, diagram, 'after', 'done');
  const errorAfter = after.expectedCalibrationError();
  t.set('ECE after', errorAfter);
  if (errorBefore < 0.03) {
    t.note('The classifier was already calibrated: every bin was within a few points of the diagonal, and still is');
  } else if (errorAfter < errorBefore / 2.0) {
    t.note('One number was enough: the bins now lie along the diagonal, and no prediction changed its answer');
  } else {
    t.note('One temperature cannot fix this: it moves every confidence the same way, and the errors here point both ways');
  }
}
