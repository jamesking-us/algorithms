// A state-space layer: a fixed-size state updated once per token by a linear recurrence, h = a*h + b*u, where
// a says how much of the old state is kept and b how much of the token's input u is written. With a and b fixed,
// every channel forgets at its own steady rate whatever arrives. In the selective version a and b are computed
// from the token itself through gates, so a marked token can be written and then kept, and another token can wipe
// the state. The task is scripted: remember the value of the token marked with a star and give it at the "?".
// Causal attention over the same tokens is run for comparison: it finds the value too, but it keeps every token
// and reads all of them for every new one, while the state's work per token never grows.
//
// The channels, gate weights and attention scores are set by hand in the input: the recurrence and the gates
// are the real mechanism, at toy size.
import { fmath, type TracedArray, type TracedGrid, type TracedPlot, type Tracer } from '#algoviz';

const KEEP = 0; // the columns of the state table
const WRITE = 1;
const STATE = 2;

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

/** A token: a digit, a starred digit to remember ("*7"), a wipe ("x") or the question ("?"). */
class Token {
  readonly text: string;
  readonly star: boolean;
  readonly wipe: boolean;
  readonly query: boolean;
  readonly value: number;

  constructor(text: string) {
    this.text = text;
    this.star = text.startsWith('*');
    this.wipe = text === 'x';
    this.query = text === '?';
    this.value = this.star ? Number.parseInt(text.slice(1), 10) : this.wipe || this.query ? 0 : Number.parseInt(text, 10);
  }
}

/** A gate between 0 and 1: the sigmoid of a bias plus a weight for each feature the token has. */
function gate(weights: number[], token: Token): number {
  let total = weights[0];
  if (token.star) {
    total += weights[1];
  }
  if (token.wipe) {
    total += weights[2];
  }
  return fmath.sigmoid(total);
}

/** What the question asks for: the value of the last starred token, or 0 if a wipe came after it. */
function recallTarget(tokens: Token[]): number {
  let target = 0;
  for (const token of tokens) {
    if (token.star) {
      target = token.value;
    }
    if (token.wipe) {
      target = 0;
    }
  }
  return target;
}

/** Causal attention from position `upto` over every position up to it: the score of a starred token is
 * `starScore`, of any other 0; the answer is the softmax-weighted sum of the values. */
function attend(tokens: Token[], upto: number, starScore: number): number {
  let top = 0.0;
  for (let i = 0; i <= upto; i++) {
    if (tokens[i].star) {
      top = starScore;
    }
  }
  let total = 0.0;
  let mixed = 0.0;
  for (let i = 0; i <= upto; i++) {
    const weight = fmath.exp((tokens[i].star ? starScore : 0.0) - top);
    total += weight;
    mixed += weight * tokens[i].value;
  }
  return mixed / total;
}

/** Fixed channels, each h = a*h + b*u with constant a and b, and optionally one selective channel whose
 * a and b are gates computed from each token. The input u of every channel is the value of a starred token
 * and 0 for any other: the projection that a real layer would learn, set by hand here. */
class StateSpace {
  readonly t: Tracer;
  readonly decays: number[];
  readonly selective: boolean;
  readonly keep: number[];
  readonly write: number[];
  readonly names: string[];
  readonly table: TracedGrid;
  readonly h: number[];
  keepMark = 'idle'; // the marks the selective channel's gates show
  writeMark = 'idle';

  constructor(t: Tracer, decays: number[], selective: boolean, keep: number[], write: number[]) {
    this.t = t;
    this.decays = decays;
    this.selective = selective;
    this.keep = keep;
    this.write = write;
    this.names = decays.map((a) => `a=${decimal(a)}`);
    if (selective) {
      this.names.push('selective');
    }
    this.table = t.table('state', this.names, ['keep a', 'write b', 'h']);
    this.h = new Array<number>(this.names.length).fill(0.0);
    for (let c = 0; c < decays.length; c++) {
      this.table.setReal(c, KEEP, decays[c]);
      this.table.setReal(c, WRITE, 1.0);
      this.table.setReal(c, STATE, 0.0);
    }
    if (selective) {
      this.table.setReal(decays.length, STATE, 0.0);
    }
  }

  /** Update every channel with one token. */
  step(token: Token): void {
    const u = token.star ? token.value : 0.0;
    for (let c = 0; c < this.decays.length; c++) {
      this.h[c] = this.decays[c] * this.h[c] + u;
      this.table.setReal(c, STATE, this.h[c]);
    }
    if (this.selective) {
      const c = this.decays.length;
      const a = gate(this.keep, token);
      const b = gate(this.write, token);
      this.h[c] = a * this.h[c] + b * token.value;
      this.table.setReal(c, KEEP, a);
      this.table.setReal(c, WRITE, b);
      this.table.setReal(c, STATE, this.h[c]);
      const keepMark = a < 0.5 ? 'rejected' : 'idle'; // a closed keep gate forgets
      const writeMark = b > 0.5 ? 'active' : 'idle'; // an open write gate stores the token
      if (keepMark !== this.keepMark) {
        this.table.mark(c, KEEP, keepMark);
        this.keepMark = keepMark;
      }
      if (writeMark !== this.writeMark) {
        this.table.mark(c, WRITE, writeMark);
        this.writeMark = writeMark;
      }
    }
  }
}

interface Input {
  tokens: string;
  decays: number[];
  selective: boolean;
  keep_gate: number[];
  write_gate: number[];
  show_cost: boolean;
  attention: boolean;
  star_score: number;
}

export function run(input: Input, t: Tracer): void {
  t.legend('target', 'Marked to remember');
  t.legend('rejected', 'Wipe / forget');
  t.legend('active', 'Write');
  const tokens = input.tokens
    .split(/\s+/)
    .filter((w) => w !== '')
    .map((text) => new Token(text));
  const n = tokens.length;
  const strip: TracedArray = t.labelledArray(
    'tokens',
    tokens.map((token) => token.value),
    tokens.map((token) => token.text),
  );
  for (let i = 0; i < n; i++) {
    if (tokens[i].star) {
      strip.mark(i, 'target');
    }
    if (tokens[i].wipe) {
      strip.mark(i, 'rejected');
    }
  }
  const model = new StateSpace(t, input.decays, input.selective, input.keep_gate, input.write_gate);
  const names = model.names;
  const memory: TracedPlot = t.plot('memory', names, 'token', 'state h');
  let cost: TracedPlot | null = null;
  if (input.show_cost) {
    cost = t.plot('work per token', ['state', 'attention'], 'token', 'multiply-adds');
  }
  const stateWork = 2 * names.length; // each channel: one multiply for a*h, one for b*u
  for (let i = 0; i < n; i++) {
    const token = tokens[i];
    strip.pointer('t', i);
    if (token.query) {
      break;
    }
    model.step(token);
    for (let c = 0; c < names.length; c++) {
      memory.add(names[c], i + 1, model.h[c]);
    }
    if (token.star || token.wipe) {
      memory.reference('to recall', token.value);
    }
    if (cost !== null) {
      cost.add('state', i + 1, stateWork);
      cost.add('attention', i + 1, 2 * (i + 1)); // a score and a weighted value for every token so far
    }
  }
  const end = tokens[n - 1].query ? n - 1 : n;
  strip.pointer('t', -1);
  const expected = recallTarget(tokens);
  for (let c = 0; c < names.length; c++) {
    const answer = model.h[c];
    const right = Math.abs(answer - expected) < 0.5;
    model.table.mark(c, STATE, right ? 'done' : 'rejected');
    t.note(`${names[c]} answers ${decimal(answer)}: ${right ? 'right' : 'wrong'}, the value to recall is ${expected}`);
  }
  if (input.attention) {
    const answer = attend(tokens, end - 1, input.star_score);
    const right = Math.abs(answer - expected) < 0.5;
    t.note(
      `Attention over all ${end} tokens answers ${decimal(answer)}: ${right ? 'right' : 'wrong'}. ` +
        `It kept ${end} keys and values; the state kept ${names.length} number(s)`,
    );
  }
}
