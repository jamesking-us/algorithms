// The alias method (Vose's version): rearrange n probabilities into n columns of equal height, each holding
// at most two outcomes, so that a sample takes one uniform column and one biased coin, whatever n is.
//
// Shares are kept exactly as integers: a weight w out of a total W becomes w * n, and a full column is W.
import { Prng, type TracedPlane, type Tracer } from '#algoviz';

/** The number to two decimal places without trailing zeros, written the same way in every language. */
function decimal(value: number): string {
  const hundredths = Math.floor(Math.abs(value) * 100.0 + 0.5);
  let text = String(Math.floor(hundredths / 100));
  if (hundredths % 100 !== 0) {
    text += '.' + String(Math.floor((hundredths % 100) / 10));
    if (hundredths % 10 !== 0) {
      text += String(hundredths % 10);
    }
  }
  return value < 0.0 && hundredths > 0 ? '-' + text : text;
}

/** The rectangle of column i from height lo to height hi. */
function bar(i: number, lo: number, hi: number): [number, number][] {
  return [[i + 0.1, lo], [i + 0.9, lo], [i + 0.9, hi], [i + 0.1, hi]];
}

function sum(values: number[]): number {
  let total = 0;
  for (const v of values) {
    total += v;
  }
  return total;
}

/**
 * Vose's construction. Returns, for each column, its own share (out of the total weight), its alias (or -1),
 * and the plane points that stand for its own part and its alias part.
 */
function build(plane: TracedPlane, labels: string[], weights: number[], t: Tracer): [number[], number[], number[], number[]] {
  const n = weights.length;
  const total = sum(weights);
  const scaled = weights.map((w) => w * n); // the share of each outcome, times n: a full column is `total`
  const own = new Array<number>(n).fill(0);
  const alias = new Array<number>(n).fill(-1);
  const ownPoint = new Array<number>(n).fill(-1);
  const aliasPoint = new Array<number>(n).fill(-1);
  const small = t.symbolStack('small');
  const large = t.symbolStack('large');
  for (let i = 0; i < n; i++) {
    plane.path(labels[i], bar(i, 0.0, scaled[i] / total), true, scaled[i] < total ? 'frontier' : 'visited', true);
  }
  for (let i = 0; i < n; i++) {
    if (scaled[i] < total) {
      small.push(labels[i]);
    } else {
      large.push(labels[i]);
    }
  }
  t.note('Each outcome\'s probability times n is drawn as a bar: a full column is 1. Bars below 1 go on the small ' +
    'list, the rest on the large list');
  while (!small.empty() && !large.empty()) {
    const lo = labels.indexOf(small.pop());
    const hi = labels.indexOf(large.pop());
    own[lo] = scaled[lo];
    alias[lo] = hi;
    const top = scaled[lo] / total;
    plane.path(labels[lo], bar(lo, 0.0, top), true, 'done', true);
    plane.path(`${labels[hi]} in column ${labels[lo]}`, bar(lo, top, 1.0), true, 'path', true);
    ownPoint[lo] = plane.add(lo + 0.5, top / 2, labels[lo]);
    aliasPoint[lo] = plane.add(lo + 0.5, (top + 1.0) / 2, labels[hi], 'diamond');
    scaled[hi] = scaled[hi] + scaled[lo] - total; // what the large one gave away to fill the column
    plane.path(labels[hi], bar(hi, 0.0, scaled[hi] / total), true, scaled[hi] < total ? 'frontier' : 'visited', true);
    if (scaled[hi] < total) {
      small.push(labels[hi]);
    } else {
      large.push(labels[hi]);
    }
  }
  // Whatever is left is exactly full: the shares always add up to n columns.
  for (const stack of [large, small]) {
    while (!stack.empty()) {
      const i = labels.indexOf(stack.pop());
      own[i] = total;
      plane.path(labels[i], bar(i, 0.0, 1.0), true, 'done', true);
      ownPoint[i] = plane.add(i + 0.5, 0.5, labels[i]);
    }
  }
  return [own, alias, ownPoint, aliasPoint];
}

/**
 * One draw: a column uniformly at random, then a coin that keeps the column's own outcome with probability
 * own / total. Returns the outcome and the column.
 */
function sample(own: number[], alias: number[], total: number, prng: Prng): [number, number] {
  const column = prng.nextInt(own.length);
  const coin = prng.nextInt(total);
  return [coin < own[column] ? column : alias[column], column];
}

/**
 * The plain way to draw: a point along the weights laid end to end, found by walking the running sum.
 * Returns the outcome and the number of comparisons.
 */
function linearSearch(weights: number[], prng: Prng): [number, number] {
  const point = prng.nextInt(sum(weights));
  let running = 0;
  for (let i = 0; i < weights.length; i++) {
    running += weights[i];
    if (point < running) {
      return [i, i + 1];
    }
  }
  return [weights.length - 1, weights.length];
}

/** Build the table, draw `samples` outcomes from it and return how often each came up. */
function aliasMethod(labels: string[], weights: number[], samples: number, shown: number, prng: Prng, t: Tracer): number[] {
  const n = weights.length;
  const total = sum(weights);
  const tallest = Math.max(...weights) * n / total;
  const plane = t.plane('columns', {
    x_min: 0, x_max: n, y_min: 0, y_max: 1.15 * Math.max(1.0, tallest),
    x_label: 'column', y_label: 'probability times n',
  });
  plane.path('full', [[0.0, 1.0], [n, 1.0]]);
  const [own, alias, ownPoint, aliasPoint] = build(plane, labels, weights, t);
  t.note(`Every column is full and holds at most two outcomes. To sample: pick a column (1 in ${n}), then keep its ` +
    'own outcome with probability equal to its own height, else take its alias');
  const counts = new Array<number>(n).fill(0);
  const histogram = t.labelledArray('samples', counts, labels);
  for (let k = 0; k < samples; k++) {
    if (k === shown) {
      t.note(`Skipping ahead: ${samples - shown} more samples, each one column and one coin`);
      t.pause();
    }
    const [outcome, column] = sample(own, alias, total, prng);
    counts[outcome]++;
    if (k < shown) {
      plane.probe(outcome === column ? ownPoint[column] : aliasPoint[column]);
      histogram.set(outcome, counts[outcome]);
    }
  }
  t.resume();
  for (let i = 0; i < n; i++) {
    histogram.set(i, counts[i]);
  }
  const table = t.table('check', ['target', 'drawn'], labels);
  for (let i = 0; i < n; i++) {
    table.set(0, i, Math.floor(samples * weights[i] / total));
    table.set(1, i, counts[i]);
  }
  let comparisons = 0;
  for (let k = 0; k < samples; k++) {
    const [, steps] = linearSearch(weights, prng);
    comparisons += steps;
  }
  t.set('linear search comparisons', comparisons);
  t.note('The target row is samples x probability, rounded down. Drawing the same number by walking the running ' +
    `sum took ${decimal(comparisons / samples)} comparisons per sample on average; the alias table takes one ` +
    'column and one coin, however many outcomes there are');
  return counts;
}

interface Input {
  labels: string[];
  weights: number[];
  samples: number;
  shown: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('frontier', 'Below 1: small');
  t.legend('visited', '1 or more: large');
  t.legend('done', 'Own share');
  t.legend('path', 'Alias share');
  aliasMethod(input.labels, input.weights, input.samples, input.shown, new Prng(input.seed), t);
}
