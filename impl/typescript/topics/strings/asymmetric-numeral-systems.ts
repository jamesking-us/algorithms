// Asymmetric numeral systems (rANS): the whole message lives in one integer, the state. Coding a
// symbol of frequency f out of a total M multiplies the state by about M / f, so it gains about
// log2(M / f) bits; renormalising shifts low bits out to a stream so the state stays small.
//
// The encoder works through the message backwards and the decoder pops the symbols off forwards,
// reading the shifted-out bits back in the opposite order, like a stack. Everything is integer
// arithmetic: frequencies out of a small total, a state below 2 * LOWER.
import { fmath, type TracedGrid, type TracedText, type Tracer } from '#algoviz';

const FREQ = 0; // the rows of the model
const START = 1;
const HUFFMAN = 2;
const SCALE = 2; // the state is kept in [LOWER, 2 * LOWER) with LOWER = SCALE * total

/** The value in binary digits, most significant first. */
function binary(value: number): string {
  let digits = '';
  while (value > 0) {
    digits = String(value % 2) + digits;
    value = Math.floor(value / 2);
  }
  return digits !== '' ? digits : '0';
}

/**
 * The code length of each symbol in a Huffman code for these frequencies, for comparison.
 *
 * Merge the two lightest groups until one is left; every merge adds a bit to each symbol in
 * them. Ties go to the group that comes first.
 */
function huffmanLengths(freqs: number[]): number[] {
  const groups = freqs.map((_, s) => [s]);
  const weights = [...freqs];
  const lengths: number[] = new Array<number>(freqs.length).fill(0);
  while (groups.length > 1) {
    let a = 0;
    for (let g = 1; g < groups.length; g++) {
      if (weights[g] < weights[a]) {
        a = g;
      }
    }
    let b = a === 0 ? 1 : 0;
    for (let g = 0; g < groups.length; g++) {
      if (g !== a && weights[g] < weights[b]) {
        b = g;
      }
    }
    const first = Math.min(a, b);
    const second = Math.max(a, b);
    for (const s of [...groups[a], ...groups[b]]) {
      lengths[s] += 1;
    }
    groups[first] = [...groups[first], ...groups[second]];
    weights[first] += weights[second];
    groups.splice(second, 1);
    weights.splice(second, 1);
  }
  return lengths.map((length) => Math.max(length, 1));
}

/** Each symbol's frequency, where its slots start, and its Huffman code length. */
function buildModel(symbols: string, freqs: number[], t: Tracer): TracedGrid {
  const model = t.table('model', ['freq', 'start', 'Huffman bits'], [...symbols]);
  const lengths = huffmanLengths(freqs);
  let below = 0;
  for (let column = 0; column < symbols.length; column++) {
    model.set(FREQ, column, freqs[column]);
    model.set(START, column, below);
    model.set(HUFFMAN, column, lengths[column]);
    below += freqs[column];
  }
  return model;
}

/** Push the symbols onto the state, last symbol first. Returns the final state. */
function encode(message: TracedText, symbols: string, model: TracedGrid, total: number, slots: TracedText,
  state: TracedText, bits: TracedText, t: Tracer): number {
  const lower = SCALE * total;
  let x = lower;
  for (let i = message.size() - 1; i >= 0; i--) {
    const column = symbols.indexOf(message.get(i));
    const f = model.get(FREQ, column);
    const start = model.get(START, column);
    // Renormalise: shift bits out until coding the symbol will land in [lower, 2 * lower).
    while (x >= 2 * SCALE * f) {
      const bit = x % 2;
      x = Math.floor(x / 2);
      state.remove(state.size() - 1);
      bits.append(String(bit));
    }
    // The symbol's x-th slot: x // f full rounds of the total, then slot x % f of its own.
    x = Math.floor(x / f) * total + start + x % f;
    state.splice(0, state.size(), binary(x));
    slots.pointer('slot', x % total);
    t.set('state', x);
    message.mark(i, 'done');
  }
  return x;
}

/** Pop the symbols off the state, first symbol first, reading bits back in from the end of the stream. */
function decode(x: number, count: number, symbols: string, model: TracedGrid, total: number, slots: TracedText,
  state: TracedText, bits: TracedText, decoded: TracedText, t: Tracer): number {
  const lower = SCALE * total;
  for (let k = 0; k < count; k++) {
    const slot = x % total;
    slots.pointer('slot', slot);
    const symbol = slots.get(slot); // the slot says which symbol was pushed last
    const column = symbols.indexOf(symbol);
    const f = model.get(FREQ, column);
    const start = model.get(START, column);
    x = f * Math.floor(x / total) + slot - start;
    state.splice(0, state.size(), binary(x));
    decoded.append(symbol);
    while (x < lower) {
      const bit = Number(bits.peek(bits.size() - 1));
      bits.remove(bits.size() - 1);
      x = 2 * x + bit;
      state.append(String(bit));
    }
    t.set('state', x);
  }
  return x;
}

/** The number to two decimal places, written the same way in every language. */
function decimal(value: number): string {
  const hundredths = Math.trunc(value * 100.0 + 0.5);
  return `${Math.floor(hundredths / 100)}.${Math.floor((hundredths % 100) / 10)}${hundredths % 10}`;
}

interface Input {
  symbols: string;
  freqs: number[];
  message: string;
}

export function run(input: Input, t: Tracer): void {
  const symbols = input.symbols;
  const freqs = input.freqs;
  t.legend('done', 'Coded');
  const model = buildModel(symbols, freqs, t);
  const total = freqs.reduce((sum, f) => sum + f, 0);
  const slots = t.text('slots', [...symbols].map((symbol, s) => symbol.repeat(freqs[s])).join(''));
  const message = t.text('message', input.message);
  const state = t.text('state', binary(SCALE * total));
  const bits = t.text('bits', '');
  t.set('state', SCALE * total);
  let x = encode(message, symbols, model, total, slots, state, bits, t);

  // Sizes: the bits shifted out, plus the final state without its leading 1, which is always there.
  const stateBits = binary(SCALE * total).length - 1;
  const ans = bits.size() + stateBits;
  let huffman = 0;
  let entropy = 0.0;
  for (const ch of message.toString()) {
    const column = symbols.indexOf(ch);
    huffman += model.value(HUFFMAN, column);
    entropy += (fmath.log(total) - fmath.log(freqs[column])) / fmath.log(2.0);
  }
  t.set('rANS bits', ans);
  t.set('Huffman bits', huffman);
  t.set('entropy', decimal(entropy));
  t.note(`${message.size()} symbols: ${bits.size()} bits shifted out and ${stateBits} for the state, ` +
    `${ans} in all; Huffman needs ${huffman}, the entropy is ${decimal(entropy)}`);

  const decoded = t.text('decoded', '');
  x = decode(x, message.size(), symbols, model, total, slots, state, bits, decoded, t);
  t.note(`The state is back at ${x}, where encoding began, and every bit has been read back`);
}
