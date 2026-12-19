// Watermarking generated text with a green list: before each token is chosen, a hash of the token
// before it splits the vocabulary into a green and a red part, and green tokens get a bonus on their
// scores. A detector that knows the hash, but not the model, counts the green tokens of a text: far
// more of them than chance would give means the text carries the watermark.
//
// The "model" is a scripted table of scores, one column per step: no language model runs here.
import type { GridSpec, TracedGrid, TracedPlot, Tracer } from '#algoviz';

const FNV_OFFSET = 2166136261;
const FNV_PRIME = 16777619;

const TOKEN = 0; // the rows of the text table
const GREENS = 1;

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

/** The 32-bit FNV-1a hash of the characters of `text`. */
function fnv1a(text: string): number {
  let h = FNV_OFFSET;
  for (let i = 0; i < text.length; i++) {
    h = (h ^ text.charCodeAt(i)) >>> 0;
    h = Math.imul(h, FNV_PRIME) >>> 0;
  }
  return h;
}

/** Is `token` on the green list that follows `previous`? The hash decides, so anyone with the key can tell. */
function isGreen(key: string, previous: string, token: string, greenPercent: number): boolean {
  return fnv1a(key + ' ' + previous + ' ' + token) % 100 < greenPercent;
}

/** Newton's method: replace a guess r by the mean of r and x / r, again and again. */
function squareRoot(x: number): number {
  if (x <= 0.0) {
    return 0.0;
  }
  let r = Math.max(x, 1.0);
  for (let i = 0; i < 40; i++) {
    r = (r + x / r) / 2.0;
  }
  return r;
}

/** How many standard deviations the green count lies above what unmarked text would give. */
function zScore(greens: number, count: number, greenPercent: number): number {
  const share = greenPercent / 100.0;
  const expected = count * share;
  const deviation = squareRoot(count * share * (1.0 - share));
  return (greens - expected) / deviation;
}

/** Pick the top-scoring token at every step. With a bias, green tokens score that much more. */
function generate(
  scores: TracedGrid,
  vocabulary: string[],
  key: string,
  start: string,
  bias: number,
  greenPercent: number,
  shown: TracedGrid,
  t: Tracer,
): string[] {
  const text: string[] = [];
  let previous = start;
  let changed = 0;
  for (let step = 0; step < scores.cols(); step++) {
    let best = -1;
    let bestScore = 0;
    let plain = 0;
    for (let v = 0; v < vocabulary.length; v++) {
      let score = scores.value(v, step);
      if (score > scores.value(plain, step)) {
        plain = v;
      }
      if (bias > 0 && isGreen(key, previous, vocabulary[v], greenPercent)) {
        scores.mark(v, step, 'visited');
        score += bias;
      }
      if (best === -1 || score > bestScore) {
        best = v;
        bestScore = score;
      }
    }
    if (bias === 0) {
      scores.mark(best, step, 'path');
    } else if (isGreen(key, previous, vocabulary[best], greenPercent)) {
      scores.mark(best, step, 'done');
    } else {
      scores.mark(best, step, 'rejected');
    }
    if (best !== plain) {
      changed += 1;
      t.set('choices changed by the watermark', changed);
    }
    previous = vocabulary[best];
    text.push(previous);
    shown.setText(TOKEN, step, previous);
  }
  return text;
}

/** Count the green tokens of a text and score the count. Needs the key and the text, not the model. */
function detect(
  text: string[],
  key: string,
  start: string,
  greenPercent: number,
  threshold: number,
  shown: TracedGrid,
  chart: TracedPlot,
  t: Tracer,
): [number, number] {
  chart.add('threshold', 1, threshold);
  chart.add('threshold', Math.max(text.length, 2), threshold);
  let greens = 0;
  let z = 0.0;
  let previous = start;
  for (let i = 0; i < text.length; i++) {
    const green = isGreen(key, previous, text[i], greenPercent);
    if (green) {
      greens += 1;
    }
    shown.set(GREENS, i, greens);
    shown.mark(GREENS, i, green ? 'done' : 'rejected');
    z = zScore(greens, i + 1, greenPercent);
    chart.add('z-score', i + 1, z);
    previous = text[i];
  }
  t.set('green tokens', greens);
  t.set('z-score', decimal(z));
  return [greens, z];
}

interface Input {
  key: string;
  start: string;
  bias: number;
  green_percent: number;
  threshold: number;
  edits: [number, string][];
  scores: GridSpec & { row_labels: string[]; col_labels: string[] };
}

export function run(input: Input, t: Tracer): void {
  t.legend('visited', 'On the green list');
  t.legend('done', 'Green token');
  t.legend('rejected', 'Red token');
  t.legend('path', 'Chosen, no watermark');
  t.legend('frontier', 'Swapped afterwards');
  const scores = t.grid('scores', input.scores);
  const vocabulary = input.scores.row_labels;
  const key = input.key;
  const start = input.start;
  const bias = input.bias;
  const greenPercent = input.green_percent;
  const threshold = input.threshold;
  const steps = input.scores.col_labels;
  const shown = t.table('text', ['token', 'greens so far'], steps);
  const chart = t.plot('detector', ['z-score', 'threshold'], 'tokens read', 'z-score');
  t.set('bias', bias);

  const text = generate(scores, vocabulary, key, start, bias, greenPercent, shown, t);

  // Somebody rewrites a few words before the text reaches the detector.
  for (const edit of input.edits) {
    text[edit[0]] = edit[1];
    shown.setText(TOKEN, edit[0], edit[1]);
    shown.mark(TOKEN, edit[0], 'frontier');
  }

  const [greens, z] = detect(text, key, start, greenPercent, threshold, shown, chart, t);
  const count = text.length;
  const most = zScore(count, count, greenPercent);
  if (z >= threshold) {
    t.note(`${greens} of ${count} tokens are green: z = ${decimal(z)}, at or above ${decimal(threshold)}. Watermark detected`);
  } else if (most < threshold) {
    t.note(
      `${greens} of ${count} tokens are green: z = ${decimal(z)}. Too short to tell: ` +
        `even ${count} green tokens out of ${count} would only give z = ${decimal(most)}`,
    );
  } else {
    t.note(`${greens} of ${count} tokens are green: z = ${decimal(z)}, below ${decimal(threshold)}. No watermark detected`);
  }
}
