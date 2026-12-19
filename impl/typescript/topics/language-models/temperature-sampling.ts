// Sampling the next token: temperature reshapes the probabilities, top-k and top-p cut off the unlikely tail, and
// a random draw picks one.
import { Prng, fmath, type GridSpec, type PlaneSpec, type TracedGrid, type TracedPlane, type Tracer } from '#algoviz';

// The colours of the outlines drawn for the temperatures being compared.
const COLOURS = ['tree', 'pivot', 'target', 'visited'];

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

/** Probabilities in proportion to e^(score / temperature). At temperature 0 the top score takes everything. */
function softmax(scores: number[], temperature: number): number[] {
  let top = 0;
  for (let i = 1; i < scores.length; i++) {
    if (scores[i] > scores[top]) {
      top = i;
    }
  }
  if (temperature <= 0.0) {
    return scores.map((_, i) => (i === top ? 1.0 : 0.0));
  }
  // Subtracting the largest score first keeps exp from overflowing; the common factor cancels in the division.
  return renormalise(scores.map((score) => fmath.exp((score - scores[top]) / temperature)));
}

/** The tokens that still have a chance, most likely first; equally likely ones in table order. */
function ranked(p: number[]): number[] {
  const order: number[] = [];
  for (let i = 0; i < p.length; i++) {
    if (p[i] > 0.0) {
      let at = order.length;
      while (at > 0 && p[order[at - 1]] < p[i]) {
        at--;
      }
      order.splice(at, 0, i);
    }
  }
  return order;
}

/** Keep only the k most likely tokens. */
function topK(p: number[], k: number): number[] {
  const kept = new Array<number>(p.length).fill(0.0);
  for (const i of ranked(p).slice(0, k)) {
    kept[i] = p[i];
  }
  return renormalise(kept);
}

/** Keep the smallest set of most likely tokens whose probabilities add up to at least `mass` (the nucleus). */
function topP(p: number[], mass: number): number[] {
  const kept = new Array<number>(p.length).fill(0.0);
  let total = 0.0;
  for (const i of ranked(p)) {
    kept[i] = p[i];
    total += p[i];
    if (total >= mass) {
      break;
    }
  }
  return renormalise(kept);
}

/** Scale what is left so that it adds up to 1 again. */
function renormalise(p: number[]): number[] {
  let total = 0.0;
  for (const value of p) {
    total += value;
  }
  return p.map((value) => value / total);
}

/** The token whose slice of the line from 0 to 1 holds `draw`: slices are laid end to end in table order. */
function pick(p: number[], draw: number): number {
  let chosen = -1;
  let cumulative = 0.0;
  for (let i = 0; i < p.length; i++) {
    if (p[i] > 0.0) {
      cumulative += p[i];
      chosen = i;
      if (draw < cumulative) {
        break;
      }
    }
  }
  return chosen;
}

/** The probabilities as the outline of a bar chart: bar i stands on the stretch from i to i + 1. */
function outline(p: number[]): [number, number][] {
  const line: [number, number][] = [[0.0, 0.0]];
  for (let i = 0; i < p.length; i++) {
    line.push([i, p[i]]);
    line.push([i + 1, p[i]]);
  }
  line.push([p.length, 0.0]);
  return line;
}

/** Add a row to the table for a distribution; a token that was cut off gets no number. */
function show(table: TracedGrid, label: string, p: number[]): void {
  const row = table.addRow(label);
  for (let i = 0; i < p.length; i++) {
    if (p[i] > 0.0) {
      table.setReal(row, i, p[i]);
    }
  }
}

/** Mark the tokens that a cut-off removed. */
function cut(plane: TracedPlane, dots: number[], before: number[], after: number[]): void {
  const gone: number[] = [];
  for (let i = 0; i < before.length; i++) {
    if (before[i] > 0.0 && after[i] === 0.0) {
      gone.push(dots[i]);
    }
  }
  if (gone.length > 0) {
    plane.markAll(gone, 'rejected');
  }
}

interface Input {
  scores: GridSpec & { col_labels: string[] };
  plane: PlaneSpec;
  compare: number[];
  temperature: number;
  top_k: number;
  top_p: number;
  draws: number;
  seed: number;
}

export function run(input: Input, t: Tracer): void {
  const table = t.grid('scores', input.scores);
  const tokens = input.scores.col_labels;
  const n = tokens.length;
  const scores = Array.from({ length: n }, (_, i) => table.realValue(0, i));
  const plane = t.plane('distribution', input.plane);
  const dots = tokens.map((token, i) => plane.add(i + 0.5, 0.0, token));
  t.legend('path', 'Sampled from');
  t.legend('rejected', 'Cut off');

  // The same scores at several temperatures: low sharpens the distribution, high flattens it.
  const compared = input.compare;
  for (let k = 0; k < compared.length; k++) {
    const name = 'T = ' + decimal(compared[k]);
    t.legend(COLOURS[k % COLOURS.length], name);
    const p = softmax(scores, compared[k]);
    show(table, name, p);
    plane.path(name, outline(p), false, COLOURS[k % COLOURS.length]);
  }

  // The distribution to draw from: the chosen temperature, then the cut-offs.
  const temperature = input.temperature;
  t.set('temperature', temperature);
  let p = softmax(scores, temperature);
  if (!compared.includes(temperature)) {
    show(table, 'T = ' + decimal(temperature), p);
  }
  plane.path('sampled from', outline(p), false, 'path');
  const k = input.top_k;
  if (0 < k && k < n) {
    t.set('top-k', k);
    const kept = topK(p, k);
    cut(plane, dots, p, kept);
    p = kept;
    show(table, 'top-k ' + String(k), p);
    plane.path('sampled from', outline(p), false, 'path');
  }
  const mass = input.top_p;
  if (mass < 1.0) {
    t.set('top-p', mass);
    const kept = topP(p, mass);
    cut(plane, dots, p, kept);
    p = kept;
    show(table, 'top-p ' + decimal(mass), p);
    plane.path('sampled from', outline(p), false, 'path');
  }

  // The same prompt, sampled again and again.
  const draws = input.draws;
  if (draws === 0) {
    return;
  }
  const prng = new Prng(input.seed);
  const outputs = t.table('outputs', ['token'], Array.from({ length: draws }, (_, d) => String(d + 1)));
  const tally = table.addRow('times drawn');
  const counts = new Array<number>(n).fill(0);
  for (let d = 0; d < draws; d++) {
    const draw = prng.nextDouble();
    t.set('draw', draw);
    const chosen = pick(p, draw);
    plane.probe(dots[chosen]);
    counts[chosen]++;
    table.set(tally, chosen, counts[chosen]);
    outputs.setText(0, d, tokens[chosen]);
  }
  let different = 0;
  for (const count of counts) {
    if (count > 0) {
      different++;
    }
  }
  t.note(`${draws} draws from the same scores gave ${different} different token` + (different === 1 ? '' : 's'));
}
