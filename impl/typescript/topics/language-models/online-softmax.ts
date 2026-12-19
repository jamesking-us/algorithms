// Online softmax: the softmax of a row of attention scores, and the attention output it weights, computed
// in one pass over the scores, a tile at a time. A running maximum keeps every exponent at or below zero; a
// running sum and a running output are kept relative to that maximum and rescaled by exp(old - new) whenever
// it grows. The whole row of scores is never needed at once, which is what lets tiled attention kernels keep
// only one tile in fast memory. The result is checked against the ordinary two-pass computation.
import { fmath, type TracedArray, type TracedGrid, type Tracer } from '#algoviz';

const MAX = 0; // the columns of the running table
const RESCALE = 1;
const SUM = 2;
const OUT1 = 3;
const OUT2 = 4;
const COLUMNS = ['max m', 'rescale', 'sum l', 'out 1', 'out 2'];
const LARGEST_EXPONENT = 709.0; // exp of anything larger is beyond the largest double, about 1.8e308

/** The number to two decimal places without trailing zeros, written the same way in every language. */
function decimal(value: number): string {
  const hundredths = Math.trunc(Math.abs(value) * 100.0 + 0.5);
  let text = String(Math.floor(hundredths / 100));
  if (hundredths % 100 !== 0) {
    text += '.' + String(Math.floor((hundredths % 100) / 10));
    if (hundredths % 10 !== 0) {
      text += String(hundredths % 10);
    }
  }
  return value < 0.0 && hundredths > 0 ? '-' + text : text;
}

/** How big a rescale factor is, for a note. */
function sizeOf(factor: number): string {
  if (factor >= 0.01) {
    return ' = ' + decimal(factor);
  }
  if (factor === 0.0) {
    return ', which is 0 in a double: the earlier terms vanish';
  }
  return ', less than 0.01';
}

/** One pass over the scores, `tile` at a time. Returns the final maximum m, the sum l of exp(score - m)
 * and the output o, the sum of exp(score - m) times each value row; the attention output is o / l. */
function onlinePass(scores: TracedArray, values: TracedGrid, tile: number, running: TracedGrid, t: Tracer): [number, number, number[]] {
  const n = scores.size();
  let m = 0.0;
  let total = 0.0;
  const out = [0.0, 0.0];
  let rescales = 0;
  for (let start = 0; start < n; start += tile) {
    const end = Math.min(start + tile, n) - 1;
    scores.range('tile', start, end);
    const row = running.addRow(end > start ? `${start + 1}-${end + 1}` : String(start + 1));
    const seen: number[] = []; // the tile is read once
    for (let i = start; i <= end; i++) {
      seen.push(scores.get(i));
    }
    let tileMax = seen[0];
    for (const s of seen) {
      tileMax = Math.max(tileMax, s);
    }
    if (start === 0) {
      m = tileMax;
      running.setText(row, RESCALE, '-');
    } else if (tileMax > m) {
      const factor = fmath.exp(m - tileMax); // the old terms were relative to m, they must be relative to tileMax
      t.note(
        `The maximum grows from ${decimal(m)} to ${tileMax}: everything summed so far is multiplied ` +
          `by exp(${decimal(m)} - ${tileMax})${sizeOf(factor)}`,
      );
      m = tileMax;
      total *= factor;
      out[0] *= factor;
      out[1] *= factor;
      rescales += 1;
      running.setReal(row, RESCALE, factor);
      running.mark(row, RESCALE, 'active');
    } else {
      running.setText(row, RESCALE, '-');
    }
    for (let k = 0; k < seen.length; k++) {
      const weight = fmath.exp(seen[k] - m); // never more than 1: the exponent is at most 0
      const v1 = values.get(start + k, 0);
      const v2 = values.get(start + k, 1);
      total += weight;
      out[0] += weight * v1;
      out[1] += weight * v2;
    }
    running.setReal(row, MAX, m);
    running.setReal(row, SUM, total);
    running.setReal(row, OUT1, out[0]);
    running.setReal(row, OUT2, out[1]);
  }
  scores.range('tile', 1, 0);
  t.set('rescales', rescales);
  return [m, total, out];
}

/** The ordinary computation, for checking: find the maximum, then sum exp(score - maximum) and the
 * weighted values, then divide. */
function twoPass(scores: number[], values: number[][]): number[] {
  let m = scores[0];
  for (const s of scores) {
    m = Math.max(m, s);
  }
  let total = 0.0;
  const out = [0.0, 0.0];
  for (let i = 0; i < scores.length; i++) {
    const weight = fmath.exp(scores[i] - m);
    total += weight;
    out[0] += weight * values[i][0];
    out[1] += weight * values[i][1];
  }
  return [out[0] / total, out[1] / total];
}

/** The softmax itself, from the final m and l: this needs a second read of every score. */
function probabilities(scores: TracedArray, values: TracedGrid, m: number, total: number, column: number): number[] {
  const result: number[] = [];
  for (let i = 0; i < scores.size(); i++) {
    const p = fmath.exp(scores.get(i) - m) / total;
    values.setReal(i, column, p);
    result.push(p);
  }
  return result;
}

interface Input {
  scores: number[];
  values: number[][];
  tile: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('active', 'Rescaled');
  const rawScores = input.scores;
  const rawValues = input.values;
  const tile = input.tile;
  const n = rawScores.length;
  const scores = t.labelledArray('scores', rawScores, rawScores.map((_, i) => `k${i + 1}`));
  const values = t.table('values', rawScores.map((_, i) => `k${i + 1}`), ['v1', 'v2', 'weight']);
  for (let i = 0; i < n; i++) {
    values.set(i, 0, rawValues[i][0]);
    values.set(i, 1, rawValues[i][1]);
  }
  const running = t.table('running', [], COLUMNS);
  t.set('tile size', tile);
  let largest = rawScores[0];
  for (const s of rawScores) {
    largest = Math.max(largest, s);
  }
  if (largest > LARGEST_EXPONENT) {
    const digits = Math.trunc(largest / fmath.log(10.0));
    t.note(
      `A naive softmax would start with exp(${largest}), about 10^${digits}: beyond the largest double ` +
        '(about 1.8 x 10^308). It overflows to infinity and infinity / infinity is not a number. ' +
        'Subtracting the maximum first keeps every exponent at or below 0',
    );
  }
  const [m, total, out] = onlinePass(scores, values, tile, running, t);
  const result = [out[0] / total, out[1] / total];
  const row = running.addRow('o / l');
  running.setReal(row, OUT1, result[0]);
  running.setReal(row, OUT2, result[1]);
  running.mark(row, OUT1, 'done');
  running.mark(row, OUT2, 'done');
  const expected = twoPass(rawScores, rawValues);
  const gap = Math.max(Math.abs(result[0] - expected[0]), Math.abs(result[1] - expected[1]));
  const agreement = gap < 1e-12 ? 'equal to 12 decimal places' : 'different';
  t.note(
    `Attention output (${decimal(result[0])}, ${decimal(result[1])}) after one pass; the two-pass ` +
      `computation gives (${decimal(expected[0])}, ${decimal(expected[1])}): ${agreement}. ` +
      'The weights themselves need a second read of the scores',
  );
  probabilities(scores, values, m, total, 2);
}
